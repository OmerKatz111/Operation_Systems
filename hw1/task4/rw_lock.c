#include "rw_lock.h"

/*
 * TODO: Implement rwlock_init.
 */
void rwlock_init(rwlock* lock) {
    // TODO: Initialize the lock structure.
    if (lock == NULL) {
        return;
    }
    semaphore_init(&lock->order_lock, 1);
    semaphore_init(&lock->mutex_read_count, 1);
    semaphore_init(&lock->rw_lock, 1);
    lock->read_count = 0;
}

/*
 * TODO: Implement rwlock_acquire_read.
 */
void rwlock_acquire_read(rwlock* lock) {
    // TODO: Allow multiple readers while ensuring no writer is active.
    if (lock == NULL) {
        return;
    }
    semaphore_wait(&lock->order_lock);
    semaphore_wait(&lock->mutex_read_count);
    lock->read_count++;
    if (lock->read_count == 1) {
        semaphore_wait(&lock->rw_lock);
    }
    semaphore_signal(&lock->mutex_read_count);
    semaphore_signal(&lock->order_lock);
}

/*
 * TODO: Implement rwlock_release_read.
 */
void rwlock_release_read(rwlock* lock) {
    // TODO: Decrement the reader count.
    if (lock == NULL) {
        return;
    }
    semaphore_wait(&lock->mutex_read_count);
    lock->read_count--;
    if (lock->read_count == 0) {
        semaphore_signal(&lock->rw_lock);
    }
    semaphore_signal(&lock->mutex_read_count);
}

/*
 * TODO: Implement rwlock_acquire_write.
 */
void rwlock_acquire_write(rwlock* lock) {
    // TODO: Ensure exclusive access for writing.
    if (lock == NULL) {
        return;
    }
    semaphore_wait(&lock->order_lock);
    semaphore_wait(&lock->rw_lock);
}

/*
 * TODO: Implement rwlock_release_write.
 */
void rwlock_release_write(rwlock* lock) {
    // TODO: Release the write lock.
    if (lock == NULL) {
        return;
    }
    semaphore_signal(&lock->rw_lock);
    semaphore_signal(&lock->order_lock);
}
