#include "plugin_sdk.h"
#include "plugin_common.h"
#include <stdlib.h>
#include <string.h>

static plugin_context_t* g_context = NULL;

const char* plugin_transform(const char* input) {
    if (!input) {
        return NULL;
    }
    
    size_t len = strlen(input);
    if (len == 0) {
        return strdup("");
    }

    size_t new_len = len + (len - 1); //one space for each char
    char* output = malloc(new_len + 1);
    if (!output) {
        return NULL;
    }
    
    size_t out_idx = 0;
    for (size_t i = 0; i < len; i++) {
        output[out_idx++] = input[i];
        if (i < len - 1) {
            output[out_idx++] = ' ';
        }
    }
    output[out_idx] = '\0';
    return output;
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return "expander";
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, plugin_get_name(), queue_size);
}