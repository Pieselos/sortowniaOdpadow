#pragma once

#include <sys/types.h>
#include "ipc.h"
#include "types.h"

/**
 * @brief Type of message sent over the cashier POSIX message queue.
 */
typedef enum KasaMsgType {
    KASA_MSG_WASTE_REPORT, /* P1-P3 -> kasa: report a sorted waste item for a driver */
    KASA_MSG_SETTLE_REQ,   /* smieciarka -> kasa: request midday or end-of-day settlement */
    KASA_MSG_SHUTDOWN      /* sortownia -> kasa: stop loop after draining pending messages */
} KasaMsgType;

/**
 * @brief Settlement period within a simulation day.
 */
typedef enum SettleKind {
    SETTLE_MIDDAY,
    SETTLE_ENDDAY,
    SETTLE_COUNT
} SettleKind;

/**
 * @brief Fixed-size binary message transmitted through the cashier POSIX message queue.
 */
typedef struct KasaMsg {
    KasaMsgType type;
    int driver_id;          /* 0 .. S - 1 (unused for KASA_MSG_SHUTDOWN) */
    wasteType waste_type;   /* valid for KASA_MSG_WASTE_REPORT */
    SettleKind settle_kind; /* valid for KASA_MSG_SETTLE_REQ */
    int day;                /* 1-based simulation day (valid for KASA_MSG_SETTLE_REQ) */
} KasaMsg;

/**
 * @brief Process-local handle to cashier IPC (POSIX message queue + per-driver settlement semaphores).
 */
typedef struct KasaHandle {
    mq_struct mq;
    sem_struct settle_sem;
} KasaHandle;

/**
 * @brief Resets KasaHandle fields to safe uninitialized values (-1, empty name, 0).
 */
void kasa_handle_reset(KasaHandle *handle);

/**
 * @brief Creates the cashier POSIX message queue and per-driver settlement semaphore set (parent process).
 * @param handle Output pointer to KasaHandle to initialize.
 * @param sem_key IPC key for the settlement semaphore set (e.g. IPC_PRIVATE).
 * @param truck_count Number of drivers S (> 0; creates S semaphores initialized to 0).
 * @return 0 on success, or -1 on error (sets errno and cleans up partially created resources).
 */
int kasa_create(KasaHandle *handle, key_t sem_key, int truck_count);

/**
 * @brief Connects a child process to the existing cashier MQ and settlement semaphore set.
 * @param handle Output pointer to KasaHandle to initialize.
 * @param mq_name Cashier queue name starting with '/' (from SharedState::kasa_mq_name).
 * @param settle_sem_id Existing SysV semaphore set ID (from SharedState::kasa_settle_sem_id).
 * @param mq_flags Queue open flags (O_RDONLY for kasa, O_WRONLY for sorters/trucks/parent).
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_connect(KasaHandle *handle, const char *mq_name, int settle_sem_id, int mq_flags);

/**
 * @brief Closes the local cashier MQ descriptor and resets the handle (child process cleanup).
 * @param handle Pointer to KasaHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_disconnect(KasaHandle *handle);

/**
 * @brief Closes and unlinks the cashier MQ and removes the settlement semaphore set (parent process cleanup).
 * @param handle Pointer to KasaHandle.
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_destroy(KasaHandle *handle);

/**
 * @brief Sends a sorted waste item report to the cashier (called by P1-P3).
 * @param handle Pointer to an open KasaHandle (O_WRONLY).
 * @param item Sorted waste item (valid wasteType and driver_id in 0 .. S - 1).
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_report_waste(const KasaHandle *handle, WasteItem item);

/**
 * @brief Sends a settlement request to the cashier and blocks until the cashier finishes settling.
 * @param handle Pointer to an open KasaHandle (O_WRONLY).
 * @param driver_id Driver index (0 .. S - 1).
 * @param kind Settlement period (SETTLE_MIDDAY or SETTLE_ENDDAY).
 * @param day Current 1-based simulation day.
 * @return 0 on success, or -1 on error/interruption (sets errno).
 */
int kasa_request_settle(const KasaHandle *handle, int driver_id, SettleKind kind, int day);

/**
 * @brief Receives a single binary KasaMsg from the cashier queue (called by kasa process).
 * @param handle Pointer to an open KasaHandle (O_RDONLY).
 * @param out Output pointer where the received message will be stored.
 * @return 0 on success, or -1 on error/interruption (sets errno).
 */
int kasa_recv(const KasaHandle *handle, KasaMsg *out);

/**
 * @brief Wakes the driver waiting on settle_sem after their settlement is complete (called by kasa process).
 * @param handle Pointer to an open KasaHandle.
 * @param driver_id Driver index (0 .. S - 1).
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_notify_settled(const KasaHandle *handle, int driver_id);

/**
 * @brief Sends a shutdown message to the cashier queue (called by sortownia during teardown).
 * @param handle Pointer to an open KasaHandle (O_WRONLY).
 * @return 0 on success, or -1 on error (sets errno).
 */
int kasa_send_shutdown(const KasaHandle *handle);
