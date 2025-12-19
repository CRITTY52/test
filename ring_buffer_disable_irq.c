/**
 * @file    ring_buffer_disable_irq.c
 * @brief   环形缓冲区关中断实现
 * @author  CRITTY.熙影
 * @date    2024-12-27
 */

#include "ring_buffer_internal.h"

#if RING_BUFFER_ENABLE_DISABLE_IRQ

/* 复用无锁实现的内部逻辑 */
extern const ring_buffer_ops_t ring_buffer_lockfree_ops;

/* Private functions ---------------------------------------------------------*/

static bool disable_irq_write(ring_buffer_instance_t *rb, uint8_t data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer) {
        return false;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    bool ret = ring_buffer_lockfree_ops.write(rb, data);
    
    IRQ_RESTORE(state);
    return ret;
}

static bool disable_irq_read(ring_buffer_instance_t *rb, uint8_t *data)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data) {
        return false;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    bool ret = ring_buffer_lockfree_ops.read(rb, data);
    
    IRQ_RESTORE(state);
    return ret;
}

static uint16_t disable_irq_write_multi(ring_buffer_instance_t *rb, const uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data || len == 0) {
        return 0;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    uint16_t ret = ring_buffer_lockfree_ops.write_multi(rb, data, len);
    
    IRQ_RESTORE(state);
    return ret;
}

static uint16_t disable_irq_read_multi(ring_buffer_instance_t *rb, uint8_t *data, uint16_t len)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb || !rb->buffer || !data || len == 0) {
        return 0;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    uint16_t ret = ring_buffer_lockfree_ops.read_multi(rb, data, len);
    
    IRQ_RESTORE(state);
    return ret;
}

static uint16_t disable_irq_available(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return 0;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    uint16_t ret = ring_buffer_lockfree_ops.available(rb);
    
    IRQ_RESTORE(state);
    return ret;
}

static uint16_t disable_irq_free_space(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return 0;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    uint16_t ret = ring_buffer_lockfree_ops.free_space(rb);
    
    IRQ_RESTORE(state);
    return ret;
}

static bool disable_irq_is_empty(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return true;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    bool ret = ring_buffer_lockfree_ops.is_empty(rb);
    
    IRQ_RESTORE(state);
    return ret;
}

static bool disable_irq_is_full(const ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return false;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    bool ret = ring_buffer_lockfree_ops.is_full(rb);
    
    IRQ_RESTORE(state);
    return ret;
}

static void disable_irq_clear(ring_buffer_instance_t *rb)
{
#if RING_BUFFER_PARANOID_CHECK
    if (!rb) {
        return;
    }
#endif
    
    irq_state_t state;
    IRQ_SAVE(state);
    
    ring_buffer_lockfree_ops.clear(rb);
    
    IRQ_RESTORE(state);
    
    RB_LOG_INFO("Disable_irq buffer cleared");
}

/* Exported constant ---------------------------------------------------------*/

const ring_buffer_ops_t ring_buffer_disable_irq_ops = {
    .write       = disable_irq_write,
    .read        = disable_irq_read,
    .write_multi = disable_irq_write_multi,
    .read_multi  = disable_irq_read_multi,
    .available   = disable_irq_available,
    .free_space  = disable_irq_free_space,
    .is_empty    = disable_irq_is_empty,
    .is_full     = disable_irq_is_full,
    .clear       = disable_irq_clear,
};

#endif /* RING_BUFFER_ENABLE_DISABLE_IRQ */
