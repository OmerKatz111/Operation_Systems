#include "plugin_sdk.h"
#include "plugin_common.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>

static pthread_mutex_t logger_stdout_lock = PTHREAD_MUTEX_INITIALIZER;

const char* plugin_transform(const char* input) {
    if(!input) {
        return NULL;
    }
    
    pthread_mutex_lock(&logger_stdout_lock);
    fputs("[logger] ", stdout);
    fwrite(input, 1, strlen(input), stdout);
    fputc('\n', stdout);
    fflush(stdout);
    pthread_mutex_unlock(&logger_stdout_lock);
    
    return input;
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return "logger";
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, plugin_get_name(), queue_size);
}