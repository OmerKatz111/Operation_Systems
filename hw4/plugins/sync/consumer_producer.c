#include "consumer_producer.h"
#include <stdlib.h>
#include <string.h>

const char* consumer_producer_init(consumer_producer_t* queue, int capacity) {
    if (!queue) {
        return "Queue pointer cannot be NULL";
    }

    if (capacity <= 0) {
        return "Capacity must be positive";
    }

    queue->items = malloc(sizeof(char*) * capacity);
    if (!queue->items) {
        return "Malloc failed";
    }

    //init monitors
    if (monitor_init(&queue->not_full_monitor) != 0 ||
        monitor_init(&queue->not_empty_monitor) != 0 ||
        monitor_init(&queue->finished_monitor) != 0) {
        free(queue->items);
        return "Monitor init failed";
    }

    queue->capacity = capacity;
    queue->count = 0;
    queue->head = 0;
    queue->tail = 0;
    queue->finished = 0;
    return NULL;
}

void consumer_producer_destroy(consumer_producer_t* queue) {
    if (!queue) {
        return;
    }
    
    //free items in the queue
    for (int i = 0; i < queue->count; ++i) {
        int idx = (queue->head + i) % queue->capacity;
        free(queue->items[idx]);
    }

    free(queue->items);
    monitor_destroy(&queue->not_full_monitor);
    monitor_destroy(&queue->not_empty_monitor);
    monitor_destroy(&queue->finished_monitor);
}

const char* consumer_producer_put(consumer_producer_t* queue, const char* item) {
    if (!queue) {
        return "Queue pointer cannot be NULL";
    }

    if (!item) {
        return "Item cannot be NULL";
    }

    if (!queue->items) {
        return "Queue not initialized";
    }
    
    pthread_mutex_lock(&queue->not_empty_monitor.mutex);

    //block if full
    while (queue->count == queue->capacity) {
        pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
        monitor_wait(&queue->not_full_monitor);
        pthread_mutex_lock(&queue->not_empty_monitor.mutex);
    }

    //copy input
    char* copy = strdup(item);
    if (!copy) {
        pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
        return "strdup failed";
    }

    queue->items[queue->tail] = copy;
    queue->tail = (queue->tail + 1) % queue->capacity;
    queue->count++;
    pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
    monitor_signal(&queue->not_empty_monitor);
    return NULL;
}

char* consumer_producer_get(consumer_producer_t* queue) {
    if (!queue) {
        return NULL;
    }

    if (!queue->items) {
        return NULL;
    }

    pthread_mutex_lock(&queue->not_empty_monitor.mutex);

    while (queue->count == 0 && !queue->finished) {
        pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
        monitor_wait(&queue->not_empty_monitor);
        pthread_mutex_lock(&queue->not_empty_monitor.mutex);
    }

    //if queue empty and finished we done
    if (queue->count == 0 && queue->finished) {
        pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
        return NULL;
    }

    char* item = queue->items[queue->head];
    queue->head = (queue->head + 1) % queue->capacity;
    queue->count--;
    pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
    monitor_signal(&queue->not_full_monitor);
    return item;
}

void consumer_producer_signal_finished(consumer_producer_t* queue) {
    if (!queue) {
        return;
    }
    
    pthread_mutex_lock(&queue->not_empty_monitor.mutex);
    queue->finished = 1;
    pthread_mutex_unlock(&queue->not_empty_monitor.mutex);
    monitor_broadcast(&queue->not_empty_monitor);
    monitor_signal(&queue->finished_monitor);
}

int consumer_producer_wait_finished(consumer_producer_t* queue) {
    if (!queue) {
        return -1;
    }

    pthread_mutex_lock(&queue->finished_monitor.mutex);
    int is_finished = queue->finished;
    pthread_mutex_unlock(&queue->finished_monitor.mutex);
    
    if (!is_finished) {
        monitor_wait(&queue->finished_monitor);
    }
    return 0;
}