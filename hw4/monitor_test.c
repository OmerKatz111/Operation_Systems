#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <stdbool.h>
#include "plugins/sync/monitor.h"

monitor_t test_monitor;
int awakened_thread_count;
pthread_mutex_t count_mutex = PTHREAD_MUTEX_INITIALIZER;

void* waiter_thread(void* arg) {
    monitor_wait(&test_monitor);
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count++;
    pthread_mutex_unlock(&count_mutex);
    return NULL;
}

//basic test
void test_simple_wait_and_signal() {
    printf("Running Test 1: Simple Wait and Signal\n");
    
    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 1");
    usleep(100000);

    monitor_signal(&test_monitor);
    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 1 PASSED\n\n");
    } else {
        printf("Test 1 FAILED: expected 1, got %d\n\n", result);
    }
}

//signal before wait test
void test_signal_before_wait() {
    printf("Running Test 2: Signal Before Wait\n");
    
    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    monitor_signal(&test_monitor);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 2");
    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 2 PASSED\n\n");
    } else {
        printf("Test 2 FAILED: expected 1, got %d\n\n", result);
    }
}

//broadcast test
void test_broadcast_releases_all_waiters() {
    #define NUM_WAITERS 5
    printf("Running Test 3: Broadcast Releases All Waiters\n");
    
    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t waiters[NUM_WAITERS];
    for (int i = 0; i < NUM_WAITERS; ++i) {
        pthread_create(&waiters[i], NULL, waiter_thread, "Test 3");
    }
    usleep(200000); //give all threads time to block on the monitor

    monitor_broadcast(&test_monitor);

    for (int i = 0; i < NUM_WAITERS; ++i) {
        pthread_join(waiters[i], NULL);
    }
    
    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);
    
    if (result == NUM_WAITERS) {
        printf("Test 3 PASSED\n\n");
    } else {
        printf("Test 3 FAILED: expected %d, got %d\n\n", NUM_WAITERS, result);
    }
}

void test_signal_then_reset_then_wait() {
    printf("Running Test 4: Signal then Reset before Wait\n");

    monitor_reset(&test_monitor); 
    monitor_signal(&test_monitor);
    monitor_reset(&test_monitor); 
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 4");
    usleep(200000); //give thread time to run and potentially block

    pthread_mutex_lock(&count_mutex);
    int awakened = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (awakened == 0) {
        printf("Test 4 PASSED\n\n");
    } else {
        printf("Test 4 FAILED: Thread did not block\n\n");
    }

    monitor_signal(&test_monitor);
    pthread_join(t, NULL);
}

void test_broadcast_then_reset_then_wait() {
    printf("Running Test 5: Broadcast then Reset then Wait\n");

    monitor_reset(&test_monitor);
    monitor_broadcast(&test_monitor);
    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 5");
    usleep(200000);

    pthread_mutex_lock(&count_mutex);
    int awakened = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (awakened == 0) {
        printf("Test 5 PASSED\n\n");
    } else {
        printf("Test 5 FAILED: Thread passed after reset.\n\n");
    }

    monitor_signal(&test_monitor);
    pthread_join(t, NULL);
}

void test_spurious_wakeup_protection() {
    printf("Running Test 6: Spurious Wakeup Protection\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 6");

    usleep(100000);

    //send spurious wakeup directly to condition variable
    pthread_mutex_lock(&test_monitor.mutex);
    pthread_cond_signal(&test_monitor.condition);
    pthread_mutex_unlock(&test_monitor.mutex);

    usleep(100000);

    pthread_mutex_lock(&count_mutex);
    int awakened = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);
    
    if (awakened != 0) {
         printf("Test 6 FAILED: Thread proceeded on spurious wakeup\n\n");
    }

    //now send a valid signal
    monitor_signal(&test_monitor);
    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int final_count = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (final_count == 1) {
        printf("Test 6 PASSED\n\n");
    } else {
        printf("Test 6 FAILED: expected 1, got %d\n\n", final_count);
    }
}

void test_no_signal_blocking() {
    printf("Running Test 7: No Signal Causes Blocking\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 7");

    usleep(500000);
    
    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 0) {
        printf("Test 7 PASSED\n\n");
    } else {
        printf("Test 7 FAILED: Thread should have blocked, but proceeded.\n\n");
    }
    
    monitor_signal(&test_monitor);
    pthread_join(t, NULL);
}

void test_broadcast_with_zero_waiters() {
    printf("Running Test 8: Broadcast with Zero Waiters\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    //broadcast when no one is waiting
    monitor_broadcast(&test_monitor);

    //create a thread and it should see the signal and not block
    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 8");
    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 8 PASSED\n\n");
    } else {
        printf("Test 8 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_signal_wakes_one_only() {
    printf("Running Test 9: Signal Wakes One Thread Only\n");

    #define NUM_WAITERS_9 3
    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t waiters[NUM_WAITERS_9];
    for (int i = 0; i < NUM_WAITERS_9; ++i) {
        pthread_create(&waiters[i], NULL, waiter_thread, "Test 9");
    }

    usleep(200000);

    //one signal
    monitor_signal(&test_monitor);

    usleep(200000);

    pthread_mutex_lock(&count_mutex);
    int awakened = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (awakened != 1) {
        printf("Test 9 FAILED: expected 1 thread to wake, but %d woke.\n\n", awakened);
    } else {
        printf("Test 9 PASSED\n\n");
    }

    monitor_broadcast(&test_monitor);

    for (int i = 0; i < NUM_WAITERS_9; ++i) {
        pthread_join(waiters[i], NULL);
    }
}

void test_reset_blocks_new_waiters() {
    printf("Running Test 10: Reset Blocks New Waiters\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t1, t2;
    pthread_create(&t1, NULL, waiter_thread, "Test 10");

    usleep(100000); //let t1 block

    monitor_signal(&test_monitor);
    pthread_join(t1, NULL);  //first thread should proceed
    
    pthread_mutex_lock(&count_mutex);
    int first_count = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);
    
    if (first_count != 1) {
        printf("Test 10 FAILED: first thread didn't wake\n\n");
        return;
    }

    monitor_reset(&test_monitor); //reset after first thread

    pthread_create(&t2, NULL, waiter_thread, "Test 10.2");
    usleep(200000); //give t2 time to run and block

    pthread_mutex_lock(&count_mutex);
    int temp_count = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (temp_count == 1) {
        printf("Test 10 PASSED\n\n");
    } else {
        printf("Test 10 FAILED: second thread should have been blocked\n\n");
    }

    monitor_signal(&test_monitor);
    pthread_join(t2, NULL);
}

void test_high_contention_broadcast() {
    #define NUM_WAITERS_11 50
    printf("Running Test 11: High Contention Broadcast\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t waiters[NUM_WAITERS_11];
    for (int i = 0; i < NUM_WAITERS_11; ++i) {
        pthread_create(&waiters[i], NULL, waiter_thread, "Test 11");
    }

    usleep(500000);

    monitor_broadcast(&test_monitor);

    for (int i = 0; i < NUM_WAITERS_11; ++i) {
        pthread_join(waiters[i], NULL);
    }

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == NUM_WAITERS_11) {
        printf("Test 11 PASSED\n\n");
    } else {
        printf("Test 11 FAILED: expected %d, got %d\n\n", NUM_WAITERS_11, result);
    }
}

void test_wait_after_signal_no_reset() {
    printf("Running Test 12: Wait After Signal Without Reset\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    monitor_signal(&test_monitor);

    pthread_t t1, t2;
    pthread_create(&t1, NULL, waiter_thread, "Test 12.1");
    pthread_join(t1, NULL);

    pthread_create(&t2, NULL, waiter_thread, "Test 12.2");
    pthread_join(t2, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 2) {
        printf("Test 12 PASSED\n\n");
    } else {
        printf("Test 12 FAILED: expected 2, got %d\n\n", result);
    }
}

void test_multiple_signals_only_one_wakeup() {
    printf("Running Test 13: Multiple Signals Only Guarantee One Wakeup\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t1;
    pthread_create(&t1, NULL, waiter_thread, "Test 13.1");
    usleep(100000);

    monitor_signal(&test_monitor);
    monitor_signal(&test_monitor); //send multiple signals but flag is already 1

    pthread_join(t1, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 13 PASSED\n\n");
    } else {
        printf("Test 13 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_signal_after_reset() {
    printf("Running Test 14: Signal After Reset\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 14");
    usleep(100000);

    monitor_reset(&test_monitor);
    monitor_signal(&test_monitor);

    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 14 PASSED\n\n");
    } else {
        printf("Test 14 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_broadcast_after_reset() {
    printf("Running Test 15: Broadcast After Reset\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 15");
    usleep(100000);

    monitor_reset(&test_monitor);
    monitor_broadcast(&test_monitor);

    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 15 PASSED\n\n");
    } else {
        printf("Test 15 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_signal_after_broadcast() {
    printf("Running Test 16: Signal After Broadcast\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 16");
    usleep(100000);

    monitor_broadcast(&test_monitor);
    monitor_signal(&test_monitor);

    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 16 PASSED\n\n");
    } else {
        printf("Test 16 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_broadcast_after_signal() {
    printf("Running Test 17: Broadcast After Signal\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 17");
    usleep(100000);

    monitor_signal(&test_monitor);
    monitor_broadcast(&test_monitor);

    pthread_join(t, NULL);

    pthread_mutex_lock(&count_mutex);
    int result = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (result == 1) {
        printf("Test 17 PASSED\n\n");
    } else {
        printf("Test 17 FAILED: expected 1, got %d\n\n", result);
    }
}

void test_signal_after_broadcast_then_reset() {
    printf("Running Test 18: Signal After Broadcast Then Reset Blocks Thread\n");

    monitor_reset(&test_monitor);
    
    pthread_mutex_lock(&count_mutex);
    awakened_thread_count = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t t;
    pthread_create(&t, NULL, waiter_thread, "Test 18");
    usleep(500000);

    monitor_broadcast(&test_monitor);
    monitor_signal(&test_monitor);
    monitor_reset(&test_monitor);

    usleep(200000);

    pthread_mutex_lock(&count_mutex);
    int awakened = awakened_thread_count;
    pthread_mutex_unlock(&count_mutex);

    if (awakened == 0) {
        printf("Test 18 PASSED\n\n");
    } else {
        printf("Test 18 FAILED: expected 0, got %d\n\n", awakened);
    }

    monitor_signal(&test_monitor);
    pthread_join(t, NULL);
}

int main() {
    monitor_init(&test_monitor);
    
    test_simple_wait_and_signal();
    test_signal_before_wait();
    test_broadcast_releases_all_waiters();
    test_signal_then_reset_then_wait();
    test_broadcast_then_reset_then_wait();
    test_spurious_wakeup_protection();
    test_no_signal_blocking();
    test_broadcast_with_zero_waiters();
    test_signal_wakes_one_only();
    test_reset_blocks_new_waiters();
    test_high_contention_broadcast();
    test_wait_after_signal_no_reset();
    test_multiple_signals_only_one_wakeup();
    test_signal_after_reset();
    test_broadcast_after_reset();
    test_signal_after_broadcast();
    test_broadcast_after_signal();
    test_signal_after_broadcast_then_reset();

    monitor_destroy(&test_monitor);
    pthread_mutex_destroy(&count_mutex);
    
    printf("All monitor tests completed successfully.\n");
    return 0;
}