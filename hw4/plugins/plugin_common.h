#ifndef PLUGIN_COMMON_H
#define PLUGIN_COMMON_H
#include "sync/consumer_producer.h"
#include "plugin_sdk.h"


typedef struct {
    const char* name;//plugin name
    consumer_producer_t queue;//work queue for this plugin instance
    pthread_t consumer_thread;//worker thread for processing items
    const char* (*next_place_work)(const char*);
    const char* (*process_function)(const char*);
} plugin_context_t;

void* plugin_consumer_thread(void* arg);

const char* common_plugin_init(const char* (*transform_func)(const char*), const char* name, int queue_size);

#endif