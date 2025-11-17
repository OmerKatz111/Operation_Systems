#ifndef CONSUMER_PRODUCER_H
#define CONSUMER_PRODUCER_H

#include "monitor.h"

typedef struct
{
    char** items;//array of string pointers
    int capacity;//maximum number of items
    int count;//current number of items
    int head;//index of the first item
    int tail;//index of next insertion point
    int finished;//flag
    monitor_t not_full_monitor;//monitor for producer blocking
    monitor_t not_empty_monitor;//monitor for consumer blocking
    monitor_t finished_monitor;//monitor for finished state
} consumer_producer_t;

const char* consumer_producer_init(consumer_producer_t* queue, int capacity);

void consumer_producer_destroy(consumer_producer_t* queue);

const char* consumer_producer_put(consumer_producer_t* queue, const char* item);

char* consumer_producer_get(consumer_producer_t* queue);

void consumer_producer_signal_finished(consumer_producer_t* queue);

int consumer_producer_wait_finished(consumer_producer_t* queue);

#endif