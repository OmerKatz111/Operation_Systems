#include "plugin_sdk.h"
#include "plugin_common.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static plugin_context_t* g_context = NULL;

const char* plugin_transform(const char* input) {
    if (!input) {
        return NULL;
    }
    
    char* output = strdup(input);
    if (!output) {
        return NULL;
    }

    for (int i = 0; output[i]; i++) {
        output[i] = toupper(output[i]);
    }
    
    return output;
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return "uppercaser";
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, plugin_get_name(), queue_size);
}