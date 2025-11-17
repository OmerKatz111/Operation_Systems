#include "local_storage.h"
#include <stdio.h>
#include <stdlib.h>
/*
 * TODO: Define the global TLS array.
 */
tls_data_t g_tls[MAX_THREADS];
semaphore g_tls_lock;
static int g_tls_initialized = 0;
static int64_t convert_pthread_t_to_int64(pthread_t thread) {
    return (int64_t)thread;
}
/*
 * TODO: Implement init_storage to initialize g_tls.
 */
void init_storage(void) {
    // TODO: Set all thread_id fields to -1 and data pointers to NULL.
    if(g_tls_initialized) {
        return;
    }
    semaphore_init(&g_tls_lock, 1);
    for (int i = 0; i < MAX_THREADS; i++) {
        g_tls[i].thread_id = -1;
        g_tls[i].data = NULL;
    }
    g_tls_initialized = 1;
}

/*
 * TODO: Implement tls_thread_alloc to allocate a TLS entry for the calling thread.
 */
void tls_thread_alloc(void) {
    // TODO: Use your synchronization mechanism to safely allocate an entry.
    if (!g_tls_initialized) {
        fprintf(stderr, "TLS Error: init_storage() must be called before tls_thread_alloc().\n");
        exit(EXIT_FAILURE);
    }
    pthread_t current_ptid = pthread_self();
    int64_t current_tid = convert_pthread_t_to_int64(current_ptid);
    int found_slot = -1;

    semaphore_wait(&g_tls_lock);
    for (int i = 0; i < MAX_THREADS; ++i) {
        if (g_tls[i].thread_id == -1) { 
            found_slot = i;
            break;
        }
    }
    if (found_slot != -1) {
        g_tls[found_slot].thread_id = current_tid;
        g_tls[found_slot].data = NULL;
    } else {
        fprintf(stderr, "thread [%lld] failed to initialize, not enough space\n", (long long)current_tid);
        semaphore_signal(&g_tls_lock);
        exit(1);
    }
    semaphore_signal(&g_tls_lock);
}

/*
 * TODO: Implement get_tls_data to retrieve the TLS data for the calling thread.
 */
void* get_tls_data(void) {
    // TODO: Search for the calling thread's entry and return its data.
    if (!g_tls_initialized) {
        fprintf(stderr, "TLS Error: init_storage() must be called before get_tls_data().\n");
        exit(EXIT_FAILURE);
    }

    pthread_t current_ptid = pthread_self();
    int64_t current_tid = convert_pthread_t_to_int64(current_ptid);
    void* data_ptr = NULL;

    semaphore_wait(&g_tls_lock);

    int found = 0;
    for (int i = 0; i < MAX_THREADS; ++i) {
        if (g_tls[i].thread_id == current_tid) {
            data_ptr = g_tls[i].data;
            found = 1;
            break;
        }
    }

    semaphore_signal(&g_tls_lock);

    if (!found) {
        fprintf(stderr, "thread [%lld] hasn't been initialized in the TLS\n", (long long)current_tid);
        exit(2);
    }
    return data_ptr;
}

/*
 * TODO: Implement set_tls_data to update the TLS data for the calling thread.
 */
void set_tls_data(void* data) {
    // TODO: Search for the calling thread's entry and set its data.
    if (!g_tls_initialized) {
        fprintf(stderr, "TLS Error: init_storage() must be called before set_tls_data().\n");
        exit(EXIT_FAILURE);
    }

    pthread_t current_ptid = pthread_self();
    int64_t current_tid = convert_pthread_t_to_int64(current_ptid);

    semaphore_wait(&g_tls_lock);

    int found = 0;
    for (int i = 0; i < MAX_THREADS; ++i) {
        if (g_tls[i].thread_id == current_tid) {
            g_tls[i].data = data;
            found = 1;
            break;
        }
    }

    semaphore_signal(&g_tls_lock);

    if (!found) {
        fprintf(stderr, "thread [%lld] hasn't been initialized in the TLS\n", (long long)current_tid);
        exit(2);
    }
}

/*
 * TODO: Implement tls_thread_free to free the TLS entry for the calling thread.
 */
void tls_thread_free(void) {
    // TODO: Reset the thread_id and data in the corresponding TLS entry.
    if (!g_tls_initialized) {
        fprintf(stderr, "TLS Error: init_storage() must be called before tls_thread_free().\n");
        return;
    }

    pthread_t current_ptid = pthread_self();
    int64_t current_tid = convert_pthread_t_to_int64(current_ptid);

    semaphore_wait(&g_tls_lock);

    int found = 0;
    for (int i = 0; i < MAX_THREADS; ++i) {
        if (g_tls[i].thread_id == current_tid) {
            g_tls[i].thread_id = -1;
            g_tls[i].data = NULL;   
            found = 1;
            break;
        }
    }
    semaphore_signal(&g_tls_lock);
}
