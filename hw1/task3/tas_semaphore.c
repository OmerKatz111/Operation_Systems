#include "tas_semaphore.h"

/*
 * TODO: Implement semaphore_init using a TAS spinlock.
 */
void spinlock_init(atomic_flag* lock) {
    atomic_flag_clear(lock);
}

void spinlock_acquire(atomic_flag* lock) {
    while(atomic_flag_test_and_set(lock)) {
        sched_yield();
    }
}

void spinlock_release(atomic_flag* lock) {
    atomic_flag_clear(lock);
}

void semaphore_init(semaphore* sem, int initial_value) {
    // TODO: Define the structure and initialize the semaphore.
    sem->value = initial_value;
    spinlock_init(&sem->tas_lock.lock);
}

/*
 * TODO: Implement semaphore_wait using the TAS spinlock mechanism.
 */
void semaphore_wait(semaphore* sem) {
    // TODO: Acquire the spinlock, decrement the semaphore value, then release the spinlock.
    while(1){
        spinlock_acquire(&sem->tas_lock.lock);
        if(sem->value > 0){
            sem->value--;
            spinlock_release(&sem->tas_lock.lock);
            break;
        }
        spinlock_release(&sem->tas_lock.lock);
        sched_yield();
    }
}

/*
 * TODO: Implement semaphore_signal using the TAS spinlock mechanism.
 */
void semaphore_signal(semaphore* sem) {
    // TODO: Acquire the spinlock, increment the semaphore value, then release the spinlock.
    spinlock_acquire(&sem->tas_lock.lock);
    sem->value++;
    spinlock_release(&sem->tas_lock.lock);
}
