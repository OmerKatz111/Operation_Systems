#include "cp_pattern.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h> 
#include "tas_semaphore.h"

#define MAX_NUMBER_VAL 999999
#define TOTAL_NUMBERS_TO_PRODUCE (MAX_NUMBER_VAL + 1)
#define MAX_MSG_LEN 256
#define QUEUE_SIZE 1000000
#define REQUIRED_ARG_COUNT 4

int queue[QUEUE_SIZE];
int queue_head = 0;
int queue_tail = 0;

semaphore queue_items; //items in queue
semaphore queue_lock;  //mutex for queue
semaphore print_lock;  //mutex for printing
semaphore producer_sync_lock; //mutex for sync
semaphore producers_done;     //all producers finished

atomic_int produced_count = 0; 
atomic_int consumed_count = 0;              
atomic_bool stop_flag = 0;         

unsigned char* numbers_bitmap = NULL;
const size_t bitmap_size = (TOTAL_NUMBERS_TO_PRODUCE + 7) / 8;

pthread_t* producer_threads = NULL;
pthread_t* consumer_threads = NULL;
int num_producers = 0;
int num_consumers = 0;

int is_queue_empty() {
    return queue_head == queue_tail;
}

void enqueue(int value) {
    queue[queue_tail] = value;
    queue_tail = (queue_tail + 1) % QUEUE_SIZE;
}

int dequeue() {
    int value = queue[queue_head];
    queue_head = (queue_head + 1) % QUEUE_SIZE;
    return value;
}

void set_bitmap_bit(int n) {
    if (n < 0 || n >= TOTAL_NUMBERS_TO_PRODUCE) 
    {
        return;
    }
    numbers_bitmap[n / 8] |= (1 << (n % 8));
}

int get_bitmap_bit(int n) {
    if (n < 0 || n >= TOTAL_NUMBERS_TO_PRODUCE)
    {
        return 1; 
    } 
    return (numbers_bitmap[n / 8] & (1 << (n % 8))) != 0;
}

void* producer_thread(void* arg) {
    long producer_id = (long)arg;
    char msg_buffer[MAX_MSG_LEN];

    while (true) {
        bool produced = false;
        int number_to_produce = rand() % TOTAL_NUMBERS_TO_PRODUCE;

        semaphore_wait(&producer_sync_lock);

        if (atomic_load(&produced_count) >= TOTAL_NUMBERS_TO_PRODUCE) {
            semaphore_signal(&producer_sync_lock);
            break;
        }

        if (!get_bitmap_bit(number_to_produce)) {
            set_bitmap_bit(number_to_produce);
            int new_count = atomic_fetch_add(&produced_count, 1) + 1;
            produced = true;

            if (new_count == TOTAL_NUMBERS_TO_PRODUCE) {
                static atomic_bool done_signaled = 0;
                if (!atomic_exchange(&done_signaled, 1)) {
                    semaphore_signal(&producers_done);
                }
            }
        }

        semaphore_signal(&producer_sync_lock);

        if (!produced) {
            sched_yield();
            continue;
        }

        snprintf(msg_buffer, MAX_MSG_LEN, "Producer %ld generated number: %d", producer_id, number_to_produce);
        print_msg(msg_buffer);

        semaphore_wait(&queue_lock);
        enqueue(number_to_produce);
        semaphore_signal(&queue_lock);
        semaphore_signal(&queue_items);
    }

    return NULL;
}

void* consumer_thread(void* arg) {
    long consumer_id = (long)arg;
    char msg_buffer[MAX_MSG_LEN];

    while (true) {
        if (atomic_load(&consumed_count) >= TOTAL_NUMBERS_TO_PRODUCE) {
            break;
        }

        semaphore_wait(&queue_items);

        semaphore_wait(&queue_lock);
        if (is_queue_empty()) {
            semaphore_signal(&queue_lock);
            continue;
        }
        int number = dequeue();
        semaphore_signal(&queue_lock);

        atomic_fetch_add(&consumed_count, 1);

        snprintf(msg_buffer, MAX_MSG_LEN,
                 "Consumer %ld checked %d. Is it divisible by 6? %s",
                 consumer_id, number, (number % 6 == 0) ? "True" : "False");
        print_msg(msg_buffer);
    }

    return NULL;
}

// /*
//  * TODO: Implement start_consumers_producers.
//  * This function should:
//  *  - Print the configuration (number of consumers, producers, seed).
//  *  - Seed the random number generator using srand().
//  *  - Create producer and consumer threads.
//  */

void start_consumers_producers(int consumers, int producers, int seed) {
    // TODO: Print configuration and start threads.
    num_consumers = consumers;
    num_producers = producers;

    printf("Number of Consumers: %d\n", num_consumers);
    printf("Number of Producers: %d\n", num_producers);
    printf("Seed: %d\n", seed);
    fflush(stdout);

    srand((unsigned int)seed); 

    semaphore_init(&queue_items, 0);          
    semaphore_init(&queue_lock, 1);           
    semaphore_init(&print_lock, 1);           
    semaphore_init(&producer_sync_lock, 1); 
    semaphore_init(&producers_done, 0);     

    atomic_store(&produced_count, 0);
    atomic_store(&consumed_count, 0);
    atomic_store(&stop_flag, 0);

    numbers_bitmap = calloc(bitmap_size, sizeof(unsigned char));
    if (!numbers_bitmap) {
        exit(EXIT_FAILURE); 
    }

    producer_threads = (pthread_t*)malloc(sizeof(pthread_t) * num_producers);
    consumer_threads = (pthread_t*)malloc(sizeof(pthread_t) * num_consumers);
    if (!producer_threads || !consumer_threads ) {
        exit(EXIT_FAILURE);
    }

    for (long i = 0; i < num_producers; ++i) {
        if (pthread_create(&producer_threads[i], NULL, producer_thread, (void*)(i + 1)) != 0) {
            exit(EXIT_FAILURE);
        }
    }

    for (long i = 0; i < num_consumers; ++i) {
        if (pthread_create(&consumer_threads[i], NULL, consumer_thread, (void*)(i + 1)) != 0) {
            exit(EXIT_FAILURE);
        }
    }
}

/*
 * TODO: Implement stop_consumers to stop all consumers threads.
 */
void stop_consumers() {
    // TODO: Stop the consumer thread with the given id.
    atomic_store(&stop_flag, 1);
    for (int i = 0; i < num_consumers; ++i) {
        semaphore_signal(&queue_items); 
    }
    for (int i = 0; i < num_consumers; ++i) {
        pthread_join(consumer_threads[i], NULL);
    }
}

/*
 * TODO: Implement print_msg to perform synchronized printing.
 */
void print_msg(const char* msg) {
    // TODO: Print the message ensuring output does not overlap.
    semaphore_wait(&print_lock);
    printf("%s\n", msg); 
    fflush(stdout);
    semaphore_signal(&print_lock);
}

/*
 * TODO: Implement wait_until_producers_produced_all_numbers 
 * The function should wait until all numbers between 0 and 1,000,000 have been produced.
 */
void wait_until_producers_produced_all_numbers() {
    // TODO: Wait until production of numbers (0 to 1,000,000) is complete.
    semaphore_wait(&producers_done);
}

/*
 * TODO: Implement wait_consumers_queue_empty to wait until queue is empty, 
 * if queue is already empty - return immediately without waiting.
 */
void wait_consumers_queue_empty() {
    // TODO: Return non-zero if the consumer queue is empty.
while (atomic_load(&consumed_count) < TOTAL_NUMBERS_TO_PRODUCE) {
        sched_yield(); 
    }
    int empty = 0;
    while(!empty) {
        semaphore_wait(&queue_lock);
        empty = is_queue_empty();
        semaphore_signal(&queue_lock);
        if (!empty) {
            sched_yield(); 
        }
    }
}

/*
 * TODO: Implement a main function that controls the producer-consumer process
 */
int main(int argc, char* argv[]) {
    // TODO: Parse arguments.
    // TODO: Start producer-consumer process.
    // TODO: Wait for threads to finish and clean up resources.
    if (argc != 4) {
        fprintf(stderr, "usage: %s [consumers] [producers] [seed]\n", argv[0]);
        return 1;
    }

    int num_c = atoi(argv[1]);
    int num_p = atoi(argv[2]);
    int seed_val = atoi(argv[3]);

    if (num_c <= 0 || num_p <= 0) {
        fprintf(stderr, "usage: %s [consumers] [producers] [seed]\n", argv[0]);
        return 1;
    }

    start_consumers_producers(num_c, num_p, seed_val);
    wait_until_producers_produced_all_numbers();
    wait_consumers_queue_empty();
    stop_consumers();

    for (int i = 0; i < num_producers; ++i) {
        pthread_join(producer_threads[i], NULL);
    }

    return 0;
}