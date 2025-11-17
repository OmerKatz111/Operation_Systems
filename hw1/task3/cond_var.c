#include "cond_var.h"


void tas_spinlock_init_internal(tas_spinlock* sl) {
    atomic_flag_clear(&sl->lock);
}

void tas_spinlock_acquire_internal(tas_spinlock* sl) {
    while (atomic_flag_test_and_set(&sl->lock)) {
        sched_yield();
    }
}

void tas_spinlock_release_internal(tas_spinlock* sl) {
    atomic_flag_clear(&sl->lock);
}

void ticket_lock_acquire_external(ticket_lock* lock) {
    int my_ticket = atomic_fetch_add(&lock->ticket, 1);
    while (atomic_load(&lock->cur_ticket) != my_ticket) {
        sched_yield();
    }
}

void ticket_lock_release_external(ticket_lock* lock) {
    atomic_fetch_add(&lock->cur_ticket, 1);
}

/*
 * TODO: Implement condition_variable_init.
 */
void condition_variable_init(condition_variable* cv) {
    if (cv == NULL) {
        return;
    }
    tas_spinlock_init_internal(&cv->internal_lock);
    cv->waiters_count = 0;
    semaphore_init(&cv->waiting_semaphore, 0);
}

/*
 * TODO: Implement condition_variable_wait.
 */
void condition_variable_wait(condition_variable* cv, ticket_lock* ext_lock) {
    if (cv == NULL || ext_lock == NULL) {
        return;
    }

    tas_spinlock_acquire_internal(&cv->internal_lock);
    cv->waiters_count++;
    ticket_lock_release_external(ext_lock);
    tas_spinlock_release_internal(&cv->internal_lock);
    semaphore_wait(&cv->waiting_semaphore);
    ticket_lock_acquire_external(ext_lock);
}

/*
 * TODO: Implement condition_variable_signal.
 */
void condition_variable_signal(condition_variable* cv) {
    if (cv == NULL) {
        return;
    }

    tas_spinlock_acquire_internal(&cv->internal_lock);

    if (cv->waiters_count > 0) {
        cv->waiters_count--;
        semaphore_signal(&cv->waiting_semaphore);
    }
    tas_spinlock_release_internal(&cv->internal_lock);
}

/*
 * TODO: Implement condition_variable_broadcast.
 */
void condition_variable_broadcast(condition_variable* cv) {
    if (cv == NULL) {
        return;
    }

    tas_spinlock_acquire_internal(&cv->internal_lock);

    int num_to_wake = cv->waiters_count;
    for (int i = 0; i < num_to_wake; ++i) {
        semaphore_signal(&cv->waiting_semaphore);
    }
    cv->waiters_count = 0;

    tas_spinlock_release_internal(&cv->internal_lock);
}