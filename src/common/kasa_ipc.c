#include "kasa.h"
#include "logger.h"
#include <errno.h>
#include <stddef.h>

void kasa_handle_reset(KasaHandle *handle) {
    if (handle == NULL) {
        return;
    }
    handle->mq.fd = (mqd_t)-1;
    handle->mq.name[0] = '\0';
    handle->settle_sem.id = -1;
    handle->settle_sem.count = 0;
}

int kasa_create(KasaHandle *handle, key_t sem_key, int truck_count) {
    if (handle == NULL || sem_key == (key_t)-1 || truck_count <= 0) {
        errno = EINVAL;
        return -1;
    }

    kasa_handle_reset(handle);

    sem_struct settle_sem;
    if (sem_create(&settle_sem, sem_key, truck_count) == -1) {
        log_pwarn("Cannot create settlement semaphores for kasa");
        return -1;
    }

    for (int i = 0; i < truck_count; i++) {
        if (sem_setval(&settle_sem, i, 0) == -1) {
            int saved_errno = errno;
            log_pwarn("Cannot initialize settlement semaphore %d for kasa", i);
            sem_destroy(&settle_sem);
            errno = saved_errno;
            return -1;
        }
    }

    mq_struct kasa_mq;
    if (mq_create(&kasa_mq, "/sortownia_kasa", (long)sizeof(KasaMsg), MAX_MSG_COUNT) == -1) {
        int saved_errno = errno;
        log_pwarn("Cannot create message queue for kasa");
        sem_destroy(&settle_sem);
        errno = saved_errno;
        return -1;
    }

    handle->mq = kasa_mq;
    handle->settle_sem = settle_sem;
    return 0;
}

int kasa_connect(KasaHandle *handle, const char *mq_name, int settle_sem_id, int mq_flags) {
    if (handle == NULL || mq_name == NULL || mq_name[0] != '/' || settle_sem_id < 0) {
        errno = EINVAL;
        return -1;
    }

    kasa_handle_reset(handle);

    sem_struct settle_sem;
    if (sem_connect_id(&settle_sem, settle_sem_id) == -1) {
        log_pwarn("Cannot connect settlement semaphores for kasa");
        return -1;
    }
    if (settle_sem.count <= 0) {
        log_warn("Invalid settlement semaphore set count (%d) for kasa", settle_sem.count);
        errno = EINVAL;
        return -1;
    }

    mq_struct kasa_mq;
    if (mq_connect(&kasa_mq, mq_name, mq_flags) == -1) {
        log_pwarn("Cannot connect message queue '%s' for kasa", mq_name);
        return -1;
    }

    handle->mq = kasa_mq;
    handle->settle_sem = settle_sem;
    return 0;
}

int kasa_disconnect(KasaHandle *handle) {
    if (handle == NULL) {
        errno = EINVAL;
        return -1;
    }

    int status = mq_disconnect(&handle->mq);
    int saved_errno = errno;
    kasa_handle_reset(handle);
    if (status == -1) {
        errno = saved_errno;
    }
    return status;
}

int kasa_destroy(KasaHandle *handle) {
    if (handle == NULL) {
        errno = EINVAL;
        return -1;
    }

    int status = 0;
    int saved_errno = 0;

    if (mq_destroy(&handle->mq) == -1) {
        status = -1;
        saved_errno = errno;
    }
    if (sem_destroy(&handle->settle_sem) == -1) {
        if (status == 0) {
            saved_errno = errno;
        }
        status = -1;
    }

    kasa_handle_reset(handle);
    if (status == -1) {
        errno = saved_errno;
    }
    return status;
}

int kasa_report_waste(const KasaHandle *handle, WasteItem item) {
    if(handle == NULL || item.driver_id < 0 || item.driver_id >= handle->settle_sem.count){
        errno = EINVAL;
        return -1;
    }
    const WasteSpec *spec = waste_get_spec(item.type);
    
    if(spec == NULL){
        log_warn("Reported waste is of unknown type");
        errno = EINVAL;
        return -1;
    }

    KasaMsg msg = {0};
    msg.type = KASA_MSG_WASTE_REPORT;
    msg.driver_id = item.driver_id;
    msg.waste_type = item.type;

    while (mq_write_binary(&handle->mq, &msg, sizeof(msg)) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

int kasa_request_settle(const KasaHandle *handle, int driver_id, SettleKind kind, int day) {
    if (handle == NULL ||
        handle->settle_sem.id == -1 ||
        driver_id < 0 || driver_id >= handle->settle_sem.count ||
        (kind != SETTLE_MIDDAY && kind != SETTLE_ENDDAY) ||
        day < 1) {
        errno = EINVAL;
        return -1;
    }

    KasaMsg msg = {0};
    msg.day = day;
    msg.driver_id = driver_id;
    msg.settle_kind = kind;
    msg.type = KASA_MSG_SETTLE_REQ;
    if (mq_write_binary(&(handle->mq), &msg, sizeof(msg)) == -1)
    {
        return -1;
    }
    while(sem_down(&handle->settle_sem, driver_id, 0) == -1){
        if(errno != EINTR){
            return -1;
        }
    }
    return 0;
    
}

int kasa_recv(const KasaHandle *handle, KasaMsg *out) {
    if (handle == NULL || handle->mq.fd == (mqd_t)-1 || out == NULL) {
        errno = EINVAL;
        return -1;
    }
    ssize_t n = mq_read_binary(&(handle->mq), out, sizeof(*out));
    if (n == -1) {
        return -1;
    }
    if (n != (ssize_t)sizeof(*out)) {
        log_warn("Unexpected KasaMsg size: %zd (expected %zu)", n, sizeof(*out));
        errno = EPROTO;
        return -1;
    }
    return 0;
}

int kasa_notify_settled(const KasaHandle *handle, int driver_id) {
    if(handle == NULL || driver_id < 0 || driver_id >= handle->settle_sem.count || handle->settle_sem.id < 0){
        errno = EINVAL;
        return -1;
    }
    if(sem_up(&(handle->settle_sem), driver_id, 0) == -1){
        log_pwarn("Cannot notify driver");
        return -1;
    }
    return 0;
}

int kasa_send_shutdown(const KasaHandle *handle) {
    if (handle == NULL || handle->mq.fd == (mqd_t)-1) {
        errno = EINVAL;
        return -1;
    }

    KasaMsg msg = {0};
    msg.type = KASA_MSG_SHUTDOWN;

    while (mq_write_binary(&(handle->mq), &msg, sizeof(msg)) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}
