/**
 * @file    ring_buffer_mutex.c
 * @brief   环形缓冲区互斥锁实现
 * @author  CRITTY.熙影
 * @date    2024-12-27
 */

#include "ring_buffer_internal.h"

#if RING_BUFFER_ENABLE_MUTEX

/* 复用无锁实现的内部逻辑 */
extern const ring_buffer_ops_t ring_buffer_lockfree_ops;

/* Exported functions (for factory) ------------------------------------------*/

bool ring_buffer_mutex_init(ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        RB_LOG_ERROR("rb is NULL");
        return false;
    }
#endif
    
    mutex_t mutex = MUTEX_CREATE();
    if (!MUTEX_IS_VALID(mutex)) {
        RB_LOG_ERROR("Mutex create failed");
        return false;
    }
    
    rb->lock = (void*)mutex;
    RB_LOG_INFO("Mutex created successfully");
    return true;
}

void ring_buffer_mutex_deinit(ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_DELETE(mutex);
    rb->lock = NULL;
    
    RB_LOG_INFO("Mutex deleted");
}

/* Private functions ---------------------------------------------------------*/

static bool mutex_write(ring_buffer_instance_t *rb, uint8_t data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock || !rb->buffer) {
        return false;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    bool ret = ring_buffer_lockfree_ops.write(rb, data);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static bool mutex_read(ring_buffer_instance_t *rb, uint8_t *data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !data || !rb->lock || !rb->buffer) {
        return false;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    bool ret = ring_buffer_lockfree_ops.read(rb, data);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static uint16_t mutex_write_multi(ring_buffer_instance_t *rb, const uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !data || len == 0 || !rb->lock || !rb->buffer) {
        return 0;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    uint16_t ret = ring_buffer_lockfree_ops.write_multi(rb, data, len);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static uint16_t mutex_read_multi(ring_buffer_instance_t *rb, uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !data || len == 0 || !rb->lock || !rb->buffer) {
        return 0;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    uint16_t ret = ring_buffer_lockfree_ops.read_multi(rb, data, len);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static uint16_t mutex_available(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return 0;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    uint16_t ret = ring_buffer_lockfree_ops.available(rb);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static uint16_t mutex_free_space(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return 0;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    uint16_t ret = ring_buffer_lockfree_ops.free_space(rb);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static bool mutex_is_empty(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return true;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    bool ret = ring_buffer_lockfree_ops.is_empty(rb);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static bool mutex_is_full(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return false;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    bool ret = ring_buffer_lockfree_ops.is_full(rb);
    
    MUTEX_UNLOCK(mutex);
    return ret;
}

static void mutex_clear(ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->lock) {
        return;
    }
#endif
    
    mutex_t mutex = (mutex_t)rb->lock;
    MUTEX_LOCK(mutex);
    
    ring_buffer_lockfree_ops.clear(rb);
    
    MUTEX_UNLOCK(mutex);
    
    RB_LOG_INFO("Mutex buffer cleared");
}

/* Exported constant ---------------------------------------------------------*/

const ring_buffer_ops_t ring_buffer_mutex_ops = {
    .write       = mutex_write,
    .read        = mutex_read,
    .write_multi = mutex_write_multi,
    .read_multi  = mutex_read_multi,
    .available   = mutex_available,
    .free_space  = mutex_free_space,
    .is_empty    = mutex_is_empty,
    .is_full     = mutex_is_full,
    .clear       = mutex_clear,
};

#endif /* RING_BUFFER_ENABLE_MUTEX */
