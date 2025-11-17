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
    char* output = strdup(input);
    if (!output) {
        return NULL;
    }

    if (len > 1) {
        char last_char = output[len - 1];
        memmove(output + 1, output, len - 1);
        output[0] = last_char;
    }
    return output;
}

__attribute__((visibility("default")))
const char* plugin_get_name(void) {
    return "rotator";
}

__attribute__((visibility("default")))
const char* plugin_init(int queue_size) {
    return common_plugin_init(plugin_transform, plugin_get_name(), queue_size);
}