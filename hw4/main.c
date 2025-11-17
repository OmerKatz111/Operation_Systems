#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <pthread.h>
#include <libgen.h>
#include <limits.h>
#include "plugins/plugin_sdk.h"

typedef const char* (*plugin_init_func_t)(int);
typedef const char* (*plugin_place_work_func_t)(const char*);
typedef void (*plugin_attach_func_t)(const char* (*)(const char*));
typedef const char* (*plugin_wait_finished_func_t)(void);
typedef const char* (*plugin_fini_func_t)(void);

typedef struct {
    plugin_init_func_t init;
    plugin_fini_func_t fini;
    plugin_place_work_func_t place_work;
    plugin_attach_func_t attach;
    plugin_wait_finished_func_t wait_finished;
    char* name;
    void* handle;
} plugin_handle_t;

void print_usage(const char* app_name) {
    printf("Usage: ./analyzer <queue_size> <plugin1> <plugin2> ... <pluginN>\n");
    printf("Arguments:\n");
    printf("  queue_size\tMaximum number of items in each plugin's queue\n");
    printf("  plugin1..N\tNames of plugins to load (without .so extension)\n");
    printf("Available plugins:\n");
    printf("  logger\t- Logs all strings that pass through\n");
    printf("  typewriter\t- Simulates typewriter effect with delays\n");
    printf("  uppercaser\t- Converts strings to uppercase\n");
    printf("  rotator\t- Move every character to the right. Last character moves to the beginning.\n");
    printf("  flipper\t- Reverses the order of characters\n");
    printf("  expander\t- Expands each character with spaces\n");
    printf("\nExample:\n");
    printf("  ./analyzer 20 uppercaser rotator logger\n");
    printf("  echo 'hello' | ./analyzer 20 uppercaser rotator logger\n");
    printf("  echo '<END>' | ./analyzer 20 uppercaser rotator logger\n");
}

int is_valid_plugin_name(const char* name) {
    if (!name || strlen(name) == 0) {
        return 0;
    }
    
    const char* valid[] = {"logger", "typewriter", "uppercaser", "rotator", "flipper", "expander"};
    for (int i = 0; i < 6; ++i)
        if (strcmp(name, valid[i]) == 0) {
            return 1;
        }
        
    return 0;
}

void cleanup_and_exit(plugin_handle_t* plugins, int plugin_count, char* argv0_copy, int exit_code) {    
    if (plugins) {
        for (int i = 0; i < plugin_count; ++i) {
            if (plugins[i].handle) {
                dlclose(plugins[i].handle);
            }

            if(plugins[i].name) {
                free(plugins[i].name);
            }
        }
        free(plugins);
    }

    if (argv0_copy) {
        free(argv0_copy);
    }

    if (exit_code == 0) {
        printf("Pipeline shutdown complete\n");
    }
    
    exit(exit_code);
}

//8 steps from the pdf:
int main(int argc, char** argv) {
    //1. parse command line arguments
    if (argc < 3) {
        fprintf(stderr, "Error: Missing arguments.\n");
        print_usage(argv[0]);
        return 1;
    }

    char *endptr;
    long val = strtol(argv[1], &endptr, 10);//better validation than atoi
    if (*endptr != '\0' || val <= 0 || val > INT_MAX) {
        fprintf(stderr, "Error: queue_size must be a positive integer.\n");
        print_usage(argv[0]);
        return 1;
    }

    int queue_size = (int)val;
    int plugin_count = argc - 2;
    plugin_handle_t* plugins = calloc(plugin_count, sizeof(plugin_handle_t));
    if (!plugins) {
        perror("Failed to allocate plugin array");
        exit(2);
    }

    char* argv0_copy = strdup(argv[0]);
    if (!argv0_copy) {
        perror("strdup failed");
        cleanup_and_exit(plugins, 0, argv0_copy, 2);
    }

    char* exe_dir = dirname(argv0_copy);

    for (int i = 0; i < plugin_count; ++i) {
        const char* cur_plugin_name = argv[i + 2];

        if (!is_valid_plugin_name(cur_plugin_name)) {
            fprintf(stderr, "Error: Invalid plugin '%s'\n", cur_plugin_name);
            print_usage(argv[0]);
            cleanup_and_exit(plugins, i, argv0_copy, 1);
        }

        char plugin_path[256];
        snprintf(plugin_path, sizeof(plugin_path), "%s/%s.so", exe_dir, cur_plugin_name);

        //2. load plugin
        plugins[i].handle = dlmopen(LM_ID_NEWLM, plugin_path, RTLD_NOW | RTLD_LOCAL);//dlmopen allows as multiple plugins of the same name
        if (!plugins[i].handle) {
            fprintf(stderr, "Error loading plugin '%s' from path '%s': %s\n", cur_plugin_name, plugin_path, dlerror());
            fprintf(stderr, "Make sure the plugin file exists and has correct permissions.\n");
            cleanup_and_exit(plugins, i, argv0_copy, 1);
        }

        plugins[i].init = (plugin_init_func_t)dlsym(plugins[i].handle, "plugin_init");
        plugins[i].place_work = (plugin_place_work_func_t)dlsym(plugins[i].handle, "plugin_place_work");
        plugins[i].attach = (plugin_attach_func_t)dlsym(plugins[i].handle, "plugin_attach");
        plugins[i].wait_finished = (plugin_wait_finished_func_t)dlsym(plugins[i].handle, "plugin_wait_finished");
        plugins[i].fini = (plugin_fini_func_t)dlsym(plugins[i].handle, "plugin_fini");

        if (!plugins[i].init || !plugins[i].place_work || !plugins[i].attach ||
            !plugins[i].wait_finished || !plugins[i].fini) {
            fprintf(stderr, "Error: Plugin '%s' is missing required symbols.\n", cur_plugin_name);
            fprintf(stderr, "Required functions: plugin_init, plugin_place_work, plugin_attach, plugin_wait_finished, plugin_fini\n");
            cleanup_and_exit(plugins, i + 1, argv0_copy, 1);
        }

        //3. init plugin
        const char* err = plugins[i].init(queue_size);
        if (err) {
            fprintf(stderr, "Error initializing plugin %s: %s\n", cur_plugin_name, err);
            cleanup_and_exit(plugins, i + 1, argv0_copy, 2);
        }

        plugins[i].name = strdup(cur_plugin_name);
        if (!plugins[i].name) {
            fprintf(stderr, "Failed to allocate plugin name\n");
            cleanup_and_exit(plugins, i + 1, argv0_copy, 2);
        }
    }

    //4. construct pipeline by attaching
    for (int i = 0; i < plugin_count - 1; ++i) {
        plugins[i].attach(plugins[i + 1].place_work);
    }

    //5. read input from stdin until <END>
    char line_buffer[1026];
    while (fgets(line_buffer, sizeof(line_buffer), stdin)) {
        size_t len = strlen(line_buffer);
        if(len >= sizeof(line_buffer) - 1 && line_buffer[len - 1] != '\n') {
            fprintf(stderr, "Error: Input line too long. Maximum length is %zu characters.\n", sizeof(line_buffer) - 2);//pdf says assume 1024
            int c;
            while ((c = getchar()) != '\n' && c != EOF); //skip the line
            continue;
        }

        line_buffer[strcspn(line_buffer, "\n")] = 0;
        if (strcmp(line_buffer, "<END>") == 0) {
            if (plugin_count > 0) {
                const char* err = plugins[0].place_work("<END>");
                if (err) {
                    fprintf(stderr, "Error placing <END> signal: %s\n", err);
                }
            }
            break;
        }

        if (plugin_count > 0) {
            const char* err = plugins[0].place_work(line_buffer);
            if(err) {
                fprintf(stderr, "Error placing work: %s\n", err);
            }
        }
    }

    //6. wait for all plugins to finish processing
    for (int i = 0; i < plugin_count; ++i){
        const char* err = plugins[i].wait_finished();
        if (err) {
            fprintf(stderr, "Error waiting for plugin %d to finish: %s\n", i, err);
        }
    }

    for (int i = 0; i < plugin_count; ++i){
        const char* err = plugins[i].fini();
        if (err) {
            fprintf(stderr, "Error during plugin %d finalization: %s\n", i, err);
        }
    }

    //7+8. cleanup and exit
    cleanup_and_exit(plugins, plugin_count, argv0_copy, 0);
}