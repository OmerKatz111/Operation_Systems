#include "tl_semaphore.h"

void ticket_lock_init(ticket_lock* lock) {
    atomic_init(&lock->ticket, 0);
    atomic_init(&lock->cur_ticket, 0);
}
void ticket_lock_acquire(ticket_lock* lock) {
    int my_ticket = atomic_fetch_add(&lock->ticket, 1);
    while (atomic_load(&lock->cur_ticket) != my_ticket) {
        sched_yield();
    }
}
void ticket_lock_release(ticket_lock* lock) {
    atomic_fetch_add(&lock->cur_ticket, 1);
}
/*
 * TODO: Implement semaphore_init for the Ticket Lock semaphore.
 */
void semaphore_init(semaphore* sem, int initial_value) {
    // TODO: Define the structure and initialize the semaphore.
    sem->value = initial_value;
    ticket_lock_init(&sem->lock);
}

/*
 * TODO: Implement semaphore_wait using the Ticket Lock mechanism.
 */
void semaphore_wait(semaphore* sem) {
    // TODO: Obtain a ticket and wait until it is your turn; then decrement the semaphore value.
    while(1){
        ticket_lock_acquire(&sem->lock);
        if(sem->value > 0){
            sem->value--;
            ticket_lock_release(&sem->lock);
            break;
        }
        ticket_lock_release(&sem->lock);
        sched_yield();
    }
}

/*
 * TODO: Implement semaphore_signal using the Ticket Lock mechanism.
 */
void semaphore_signal(semaphore* sem) {
    // TODO: Increment the semaphore value and allow the next ticket holder to proceed.
    ticket_lock_acquire(&sem->lock);
    sem->value++;
    ticket_lock_release(&sem->lock);
}
