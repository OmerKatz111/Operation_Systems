#include "plugin_sdk.h"
#include "plugin_common.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>

static pthread_mutex_t typewriter_stdout_lock = PTHREAD_MUTEX_INITIALIZER;
static plugin_context_t* g_context = NULL;

const char* plugin_transform(const char* input) {
    if (!input) {
        return NULL;
    }
    
    pthread_mutex_lock(&typewriter_stdout_lock);
    const char* prefix = "[typewriter] ";
    for (int i = 0; prefix[i] != '\0'; i++) {
        usleep(100000); // 100ms
        putchar(prefix[i]);
        fflush(stdout);
    }

    for (int i = 0; input[i] != '\0'; i++) {
        usleep(100000); //100ms
        putchar(input[i]);
        fflush(stdout);
    }
    
    printf("\n");
    fflush(stdout);
    pthread_mutex_unlock(&typewriter_stdout_lock);
    return strdup(input);
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return "typewriter";
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, plugin_get_name(), queue_size);
}