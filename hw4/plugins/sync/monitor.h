#ifndef MONITOR_H
#define MONITOR_H
#include <pthread.h>

typedef struct
{
    pthread_mutex_t mutex;//mutex for thread safety
    pthread_cond_t condition;//cv
    int signaled;//flag
} monitor_t;

int monitor_init(monitor_t* monitor);

void monitor_destroy(monitor_t* monitor);

void monitor_signal(monitor_t* monitor);

void monitor_reset(monitor_t* monitor);

int monitor_wait(monitor_t* monitor);

void monitor_broadcast(monitor_t* monitor);

#endif