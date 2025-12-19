/**
 * @file    ring_buffer_lockfree.c
 * @brief   环形缓冲区无锁实现
 * @author  CRITTY.熙影
 * @date    2024-12-27
 */

#include "ring_buffer_internal.h"

#if RING_BUFFER_ENABLE_LOCKFREE

/* Private functions ---------------------------------------------------------*/

static bool lockfree_write(ring_buffer_instance_t *rb, uint8_t data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer) {
        RB_LOG_ERROR("Invalid instance");
        return false;
    }
#endif
    
    uint16_t next_head = (rb->head + 1) % rb->size;
    
    if (next_head == rb->tail) {
#if RING_BUFFER_ENABLE_STATISTICS
        rb->stats.overflow_count++;
#endif
        RB_LOG_WARN("Buffer full");
        return false;
    }
    
    rb->buffer[rb->head] = data;
    rb->head = next_head;
    
#if RING_BUFFER_ENABLE_STATISTICS
    rb->stats.write_count++;
#endif
    
    return true;
}

static bool lockfree_read(ring_buffer_instance_t *rb, uint8_t *data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data) {
        RB_LOG_ERROR("Invalid parameters");
        return false;
    }
#endif
    
    if (rb->tail == rb->head) {
        RB_LOG_WARN("Buffer empty");
        return false;
    }
    
    *data = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % rb->size;
    
#if RING_BUFFER_ENABLE_STATISTICS
    rb->stats.read_count++;
#endif
    
    return true;
}

static uint16_t lockfree_write_multi(ring_buffer_instance_t *rb, const uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data || len == 0) {
        RB_LOG_ERROR("Invalid parameters");
        return 0;
    }
#endif
    
    uint16_t free = rb_free_space_internal(rb);
    uint16_t to_write = (len > free) ? free : len;
    
    if (to_write == 0) {
#if RING_BUFFER_ENABLE_STATISTICS
        rb->stats.overflow_count++;
#endif
        RB_LOG_WARN("Buffer full");
        return 0;
    }
    
    uint16_t head = rb->head;
    uint16_t size = rb->size;
    
    if (head + to_write <= size) {
        memcpy(&rb->buffer[head], data, to_write);
        rb->head = (head + to_write) % size;
    } else {
        uint16_t first_chunk = size - head;
        uint16_t second_chunk = to_write - first_chunk;
        
        memcpy(&rb->buffer[head], data, first_chunk);
        memcpy(&rb->buffer[0], &data[first_chunk], second_chunk);
        
        rb->head = second_chunk;
    }
    
#if RING_BUFFER_ENABLE_STATISTICS
    rb->stats.write_count += to_write;
    if (to_write < len) {
        rb->stats.overflow_count++;
    }
#endif
    
    if (to_write < len) {
        RB_LOG_WARN("Partial write: requested=%u, written=%u", len, to_write);
    }
    
    return to_write;
}

static uint16_t lockfree_read_multi(ring_buffer_instance_t *rb, uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data || len == 0) {
        RB_LOG_ERROR("Invalid parameters");
        return 0;
    }
#endif
    
    uint16_t available = rb_available_internal(rb);
    uint16_t to_read = (len > available) ? available : len;
    
    if (to_read == 0) {
        RB_LOG_WARN("Buffer empty");
        return 0;
    }
    
    uint16_t tail = rb->tail;
    uint16_t size = rb->size;
    
    if (tail + to_read <= size) {
        memcpy(data, &rb->buffer[tail], to_read);
        rb->tail = (tail + to_read) % size;
    } else {
        uint16_t first_chunk = size - tail;
        uint16_t second_chunk = to_read - first_chunk;
        
        memcpy(data, &rb->buffer[tail], first_chunk);
        memcpy(&data[first_chunk], &rb->buffer[0], second_chunk);
        
        rb->tail = second_chunk;
    }
    
#if RING_BUFFER_ENABLE_STATISTICS
    rb->stats.read_count += to_read;
#endif
    
    if (to_read < len) {
        RB_LOG_WARN("Partial read: requested=%u, read=%u", len, to_read);
    }
    
    return to_read;
}

static uint16_t lockfree_available(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return 0;
    }
#endif
    return rb_available_internal(rb);
}

static uint16_t lockfree_free_space(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return 0;
    }
#endif
    return rb_free_space_internal(rb);
}

static bool lockfree_is_empty(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return true;
    }
#endif
    return (rb->head == rb->tail);
}

static bool lockfree_is_full(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return false;
    }
#endif
    return ((rb->head + 1) % rb->size == rb->tail);
}

static void lockfree_clear(ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return;
    }
#endif
    
    rb->tail = rb->head;
    
#if RING_BUFFER_ENABLE_STATISTICS
    rb->stats.write_count = 0;
    rb->stats.read_count = 0;
    rb->stats.overflow_count = 0;
#endif
    
    RB_LOG_INFO("Lockfree buffer cleared");
}

/* Exported constant ---------------------------------------------------------*/

const ring_buffer_ops_t ring_buffer_lockfree_ops = {
    .write       = lockfree_write,
    .read        = lockfree_read,
    .write_multi = lockfree_write_multi,
    .read_multi  = lockfree_read_multi,
    .available   = lockfree_available,
    .free_space  = lockfree_free_space,
    .is_empty    = lockfree_is_empty,
    .is_full     = lockfree_is_full,
    .clear       = lockfree_clear,
};

#endif /* RING_BUFFER_ENABLE_LOCKFREE */
