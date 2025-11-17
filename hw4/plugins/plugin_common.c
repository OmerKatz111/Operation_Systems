#include "plugin_common.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static plugin_context_t* g_context = NULL;

void* plugin_consumer_thread(void* arg) {
    plugin_context_t* ctx = (plugin_context_t*)arg;

    if (!ctx) {
        return NULL;
    }

    while (1) {
        char* item = consumer_producer_get(&ctx->queue);
        if (item == NULL) {
            break;
        }

        if (strcmp(item, "<END>") == 0) {
            //pass <END> if there is more plugin
            if (ctx->next_place_work) {
                ctx->next_place_work("<END>");
            }
            free(item);
            consumer_producer_signal_finished(&ctx->queue);
            break;
        }

        const char* result = ctx->process_function(item);

        if (result == NULL) {
            fprintf(stderr, "[ERROR][%s] plugin_transform returned NULL\n", ctx->name);
            free(item);
            continue; //skip
        }

        if (ctx->next_place_work) {
            ctx->next_place_work(result);
            if(result != item) {
                free(item);
            }
        }
        else {
            free((void*)result);//last plugin
            if(result != item) {
                free(item);
            }
        }
    }
    return NULL;
}

const char* common_plugin_init(const char* (*transform_func)(const char*), const char* name, int queue_size) {
    if (g_context) {
        return "Plugin already initialized.";
    }

    if(!transform_func){
        return "Transform function cannot be NULL.";
    }

    if(!name) {
        return "Plugin name cannot be NULL.";
    }

    if(queue_size <= 0) {
        return "Queue size must be a positive integer.";
    }

    g_context = calloc(1, sizeof(plugin_context_t));
    if (!g_context) {
        return "Failed to allocate context.";
    }

    g_context->name = name;
    g_context->process_function = transform_func;
    const char* queue_err = consumer_producer_init(&g_context->queue, queue_size);
    if (queue_err) {
        free(g_context);
        g_context = NULL;
        return queue_err;
    }

    if (pthread_create(&g_context->consumer_thread, NULL, plugin_consumer_thread, g_context) != 0) {
        consumer_producer_destroy(&g_context->queue);
        free(g_context);
        g_context = NULL;
        return "Failed to create worker thread.";
    }

    return NULL;
}

__attribute__((visibility("default")))
const char* plugin_place_work(const char* str) {
    if (!g_context) {
        return "Plugin not initialized.";
    }

    if (!str) {
        return "Input string cannot be NULL.";
    }

    return consumer_producer_put(&g_context->queue, str);
}

__attribute__((visibility("default")))
void plugin_attach(const char* (*next_place_work_func)(const char*)) {
    if (!g_context) {
        return;
    }

    g_context->next_place_work = next_place_work_func;
}

__attribute__((visibility("default")))
const char* plugin_wait_finished(void) {
    if (!g_context) 
    {
        return "Plugin not initialized.";
    }

    if (pthread_join(g_context->consumer_thread, NULL) != 0) {
        return "Failed to join worker thread.";
    }

    return NULL;
}

__attribute__((visibility("default")))
const char* plugin_fini(void) {
    if (!g_context) {
        return "Plugin not initialized.";
    }
    
    consumer_producer_destroy(&g_context->queue);
    free(g_context);
    g_context = NULL;
    return NULL;
}