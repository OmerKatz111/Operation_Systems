#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>
#include "plugins/sync/consumer_producer.h"

consumer_producer_t queue;
int items_produced = 0;
int items_consumed = 0;
pthread_mutex_t count_mutex = PTHREAD_MUTEX_INITIALIZER;

//generic producer thread for tests
void* producer_thread(void* arg) {
    int num_items = *(int*)arg;
    for (int i = 0; i < num_items; ++i) {
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "item-%d", i);
        consumer_producer_put(&queue, buffer);
        
        pthread_mutex_lock(&count_mutex);
        items_produced++;
        pthread_mutex_unlock(&count_mutex);
    }
    return NULL;
}

//generic consumer thread for tests
void* consumer_thread(void* arg) {
    while (1) {
        char* item = consumer_producer_get(&queue);
        if (item == NULL) {
            break; //queue is finished and empty
        }
        
        pthread_mutex_lock(&count_mutex);
        items_consumed++;
        pthread_mutex_unlock(&count_mutex);
        free(item);
    }
    return NULL;
}

//checks basic one producer one consumer case
void test_basic_functionality() {
    printf("Running Test 1: Basic Functionality\n");
    consumer_producer_init(&queue, 10);
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);
    
    int num_items = 5;
    pthread_t prod, cons;
    pthread_create(&prod, NULL, producer_thread, &num_items);
    pthread_create(&cons, NULL, consumer_thread, NULL);

    pthread_join(prod, NULL);
    consumer_producer_signal_finished(&queue); //signal after producer is done
    pthread_join(cons, NULL);

    pthread_mutex_lock(&count_mutex);
    int produced = items_produced;
    int consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    if (produced == 5 && consumed == 5) {
        printf("Test 1 PASSED\n\n");
    } else {
        printf("Test 1 FAILED: produced %d, consumed %d\n\n", produced, consumed);
        exit(1);
    }
    consumer_producer_destroy(&queue);
}

//make sure a producer waits when the queue is full
void test_producer_blocking() {
    printf("Running Test 2: Producer Blocking\n");
    consumer_producer_init(&queue, 2); //small queue to force blocking
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    int num_items = 3;
    pthread_t prod;
    pthread_create(&prod, NULL, producer_thread, &num_items);

    usleep(200000); //give producer time to fill the queue and block
    
    pthread_mutex_lock(&count_mutex);
    int produced_so_far = items_produced;
    pthread_mutex_unlock(&count_mutex);
    
    if (produced_so_far != 2) {
        printf("Test 2 FAILED: Producer should be blocked after 2 items, but produced %d\n\n", produced_so_far);
        exit(1);
    }

    //consume one item to unblock the producer
    char* item = consumer_producer_get(&queue);
    free(item);

    pthread_join(prod, NULL); //producer should now finish

    pthread_mutex_lock(&count_mutex);
    int final_produced = items_produced;
    pthread_mutex_unlock(&count_mutex);

    if (final_produced != 3) {
        printf("Test 2 FAILED: Producer did not finish after unblock\n\n");
        exit(1);
    }
    
    consumer_producer_signal_finished(&queue);
    consumer_producer_destroy(&queue);
    printf("Test 2 PASSED\n\n");
}

//makes sure a consumer waits when the queue is empty
void test_consumer_blocking() {
    printf("Running Test 3: Consumer Blocking\n");
    consumer_producer_init(&queue, 5);
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t cons;
    pthread_create(&cons, NULL, consumer_thread, NULL);
    
    usleep(200000); //give consumer time to run and block
    
    pthread_mutex_lock(&count_mutex);
    int consumed_so_far = items_consumed;
    pthread_mutex_unlock(&count_mutex);
    
    if (consumed_so_far != 0) {
        printf("Test 3 FAILED: Consumer should be blocked, but consumed %d items\n\n", consumed_so_far);
        exit(1);
    }

    //produce an item to unblock the consumer
    consumer_producer_put(&queue, "unblock");
    
    consumer_producer_signal_finished(&queue);
    pthread_join(cons, NULL);

    pthread_mutex_lock(&count_mutex);
    int final_consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    if (final_consumed != 1) {
        printf("Test 3 FAILED: Consumer did not consume item after unblock\n\n");
        exit(1);
    }

    consumer_producer_destroy(&queue);
    printf("Test 3 PASSED\n\n");
}

//checks that a blocked consumer wakes up and exits on shutdown
void test_shutdown_wakes_consumer() {
    printf("Running Test 4: Shutdown Wakes Blocked Consumer\n");
    consumer_producer_init(&queue, 5);
    
    pthread_mutex_lock(&count_mutex);
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t cons;
    pthread_create(&cons, NULL, consumer_thread, NULL);
    
    usleep(200000); //give consumer time to block

    consumer_producer_signal_finished(&queue); //this should wake the consumer
    pthread_join(cons, NULL);

    pthread_mutex_lock(&count_mutex);
    int final_consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    if (final_consumed == 0) {
        printf("Test 4 PASSED\n\n");
    } else {
        printf("Test 4 FAILED: Consumer should not have consumed any items\n\n");
        exit(1);
    }
    consumer_producer_destroy(&queue);
}

//stress test with multiple producers and consumers for race conditions
void test_multi_producer_consumer() {
    #define NUM_PRODUCERS 4
    #define NUM_CONSUMERS 4
    #define ITEMS_PER_PRODUCER 100
    
    printf("Running Test 5: Multi-Producer/Multi-Consumer Stress Test\n");
    consumer_producer_init(&queue, 10);
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t producers[NUM_PRODUCERS];
    pthread_t consumers[NUM_CONSUMERS];
    int num_items = ITEMS_PER_PRODUCER;

    for (int i = 0; i < NUM_CONSUMERS; ++i) {
        pthread_create(&consumers[i], NULL, consumer_thread, NULL);
    }
    for (int i = 0; i < NUM_PRODUCERS; ++i) {
        pthread_create(&producers[i], NULL, producer_thread, &num_items);
    }

    //wait for all producers to finish
    for (int i = 0; i < NUM_PRODUCERS; ++i) {
        pthread_join(producers[i], NULL);
    }

    //signal shutdown and wait for consumers
    consumer_producer_signal_finished(&queue);
    for (int i = 0; i < NUM_CONSUMERS; ++i) {
        pthread_join(consumers[i], NULL);
    }

    pthread_mutex_lock(&count_mutex);
    int final_produced = items_produced;
    int final_consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    int total_expected = NUM_PRODUCERS * ITEMS_PER_PRODUCER;
    if (final_produced == total_expected && final_consumed == total_expected) {
        printf("Test 5 PASSED\n\n");
    } else {
        printf("Test 5 FAILED: produced %d, consumed %d, expected %d\n\n", final_produced, final_consumed, total_expected);
        exit(1);
    }
    consumer_producer_destroy(&queue);
}

//test multiple consumers with one producer
void test_one_producer_multiple_consumers() {
    #define NUM_CONSUMERS_TEST6 3
    printf("Running Test 6: One Producer Multiple Consumers\n");
    consumer_producer_init(&queue, 5);
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t consumers[NUM_CONSUMERS_TEST6];
    pthread_t prod;
    int num_items = 9; //3 items per consumer

    //start consumers first
    for (int i = 0; i < NUM_CONSUMERS_TEST6; ++i) {
        pthread_create(&consumers[i], NULL, consumer_thread, NULL);
    }
    
    //start producer
    pthread_create(&prod, NULL, producer_thread, &num_items);
    pthread_join(prod, NULL);
    
    consumer_producer_signal_finished(&queue);
    for (int i = 0; i < NUM_CONSUMERS_TEST6; ++i) {
        pthread_join(consumers[i], NULL);
    }

    pthread_mutex_lock(&count_mutex);
    int final_produced = items_produced;
    int final_consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    if (final_produced == 9 && final_consumed == 9) {
        printf("Test 6 PASSED\n\n");
    } else {
        printf("Test 6 FAILED: produced %d, consumed %d\n\n", final_produced, final_consumed);
        exit(1);
    }
    consumer_producer_destroy(&queue);
}

//test multiple producers with one consumer
void test_multiple_producers_one_consumer() {
    #define NUM_PRODUCERS_TEST7 3
    printf("Running Test 7: Multiple Producers One Consumer\n");
    consumer_producer_init(&queue, 5);
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    pthread_t producers[NUM_PRODUCERS_TEST7];
    pthread_t cons;
    int num_items = 4; //4 items per producer

    //start consumer first
    pthread_create(&cons, NULL, consumer_thread, NULL);
    
    //start producers
    for (int i = 0; i < NUM_PRODUCERS_TEST7; ++i) {
        pthread_create(&producers[i], NULL, producer_thread, &num_items);
    }
    
    //wait for producers
    for (int i = 0; i < NUM_PRODUCERS_TEST7; ++i) {
        pthread_join(producers[i], NULL);
    }
    
    consumer_producer_signal_finished(&queue);
    pthread_join(cons, NULL);

    pthread_mutex_lock(&count_mutex);
    int final_produced = items_produced;
    int final_consumed = items_consumed;
    pthread_mutex_unlock(&count_mutex);

    int expected = NUM_PRODUCERS_TEST7 * num_items;
    if (final_produced == expected && final_consumed == expected) {
        printf("Test 7 PASSED\n\n");
    } else {
        printf("Test 7 FAILED: produced %d, consumed %d, expected %d\n\n", final_produced, final_consumed, expected);
        exit(1);
    }
    consumer_producer_destroy(&queue);
}

//test queue capacity limits
void test_queue_capacity_enforcement() {
    printf("Running Test 8: Queue Capacity Enforcement\n");
    consumer_producer_init(&queue, 3); //small capacity
    
    pthread_mutex_lock(&count_mutex);
    items_produced = 0;
    items_consumed = 0;
    pthread_mutex_unlock(&count_mutex);

    //fill queue to capacity
    consumer_producer_put(&queue, "item1");
    consumer_producer_put(&queue, "item2");
    consumer_producer_put(&queue, "item3");
    
    //check queue is full
    if (queue.count != 3) {
        printf("Test 8 FAILED: Queue count should be 3, got %d\n\n", queue.count);
        exit(1);
    }
    
    //consume one item
    char* item = consumer_producer_get(&queue);
    free(item);
    
    if (queue.count != 2) {
        printf("Test 8 FAILED: Queue count should be 2 after get, got %d\n\n", queue.count);
        exit(1);
    }
    
    //add one more
    consumer_producer_put(&queue, "item4");
    
    if (queue.count != 3) {
        printf("Test 8 FAILED: Queue count should be 3 again, got %d\n\n", queue.count);
        exit(1);
    }
    
    printf("Test 8 PASSED\n\n");
    consumer_producer_destroy(&queue);
}

//test circular buffer wraparound
void test_circular_buffer_wraparound() {
    printf("Running Test 9: Circular Buffer Wraparound\n");
    consumer_producer_init(&queue, 4);
    
    //fill and empty multiple times to test wraparound
    for (int cycle = 0; cycle < 3; ++cycle) {
        //fill queue
        for (int i = 0; i < 4; ++i) {
            char buffer[32];
            snprintf(buffer, sizeof(buffer), "cycle%d-item%d", cycle, i);
            consumer_producer_put(&queue, buffer);
        }
        
        //empty queue
        for (int i = 0; i < 4; ++i) {
            char* item = consumer_producer_get(&queue);
            free(item);
        }
    }
    
    //check queue is empty
    if (queue.count != 0) {
        printf("Test 9 FAILED: Queue should be empty, count = %d\n\n", queue.count);
        exit(1);
    }
    
    printf("Test 9 PASSED\n\n");
    consumer_producer_destroy(&queue);
}

//test empty queue behavior
void test_empty_queue_behavior() {
    printf("Running Test 10: Empty Queue Behavior\n");
    consumer_producer_init(&queue, 5);
    
    //signal finished on empty queue
    consumer_producer_signal_finished(&queue);
    
    //try to get from empty queue
    char* item = consumer_producer_get(&queue);
    if (item != NULL) {
        printf("Test 10 FAILED: Should return NULL from empty finished queue\n\n");
        free(item);
        exit(1);
    }
    
    printf("Test 10 PASSED\n\n");
    consumer_producer_destroy(&queue);
}

//test wait_finished
void* waiter_thread_func(void* arg) {
    consumer_producer_wait_finished(&queue);
    return NULL;
}

void test_wait_finished_functionality() {
    printf("Running Test 11: Wait Finished Functionality\n");
    consumer_producer_init(&queue, 5);
    
    pthread_t waiter_thread;
    
    //start a thread that waits for finished
    pthread_create(&waiter_thread, NULL, waiter_thread_func, NULL);
    
    //give waiter time to start waiting
    usleep(100000);
    
    //signal finished
    consumer_producer_signal_finished(&queue);
    
    //waiter should now complete
    pthread_join(waiter_thread, NULL);
    
    printf("Test 11 PASSED\n\n");
    consumer_producer_destroy(&queue);
}

int main() {
    test_basic_functionality();
    test_producer_blocking();
    test_consumer_blocking();
    test_shutdown_wakes_consumer();
    test_multi_producer_consumer();
    test_one_producer_multiple_consumers();
    test_multiple_producers_one_consumer();
    test_queue_capacity_enforcement();
    test_circular_buffer_wraparound();
    test_empty_queue_behavior();
    test_wait_finished_functionality();
    
    printf("All consumer-producer tests completed successfully.\n");
    return 0;
}