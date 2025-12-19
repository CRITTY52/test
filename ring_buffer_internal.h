/**
 * @file    ring_buffer_internal.h
 * @brief   环形缓冲区内部接口（策略实现层使用）
 * @author  CRITTY.熙影
 * @date    2024-12-27
 * @note    此文件不对外暴露，仅供内部策略实现使用
 */
 
#ifndef __RING_BUFFER_INTERNAL_H
#define __RING_BUFFER_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "ring_buffer.h"
#include "ring_buffer_config.h"

/* Forward declarations ---------------------------------------------------------*/
typedef struct ring_buffer_ops ring_buffer_ops_t;

/* Internal types ---------------------------------------------------------------*/

/**
 * @brief 环形缓冲区实例结构（内部实现）
 */
typedef struct ring_buffer_instance {
    uint8_t *buffer;                    /**< 数据缓冲区指针 */
    uint16_t size;                      /**< 缓冲区总大小 */
    volatile uint16_t head;             /**< 写指针 */
    volatile uint16_t tail;             /**< 读指针 */
    void *lock;                         /**< 锁句柄 */
    const ring_buffer_ops_t *ops;       /**< 操作接口指针 */
    bool is_used;                       /**< 实例是否被使用 */
    
#if RING_BUFFER_ENABLE_STATISTICS
    ring_buffer_stats_t stats;          /**< 统计信息 */
#endif
} ring_buffer_instance_t;

/**
 * @brief 操作接口结构体（策略模式）
 */
struct ring_buffer_ops {
    bool (*write)(ring_buffer_instance_t *rb, uint8_t data);
    bool (*read)(ring_buffer_instance_t *rb, uint8_t *data);
    uint16_t (*write_multi)(ring_buffer_instance_t *rb, const uint8_t *data, uint16_t len);
    uint16_t (*read_multi)(ring_buffer_instance_t *rb, uint8_t *data, uint16_t len);
    uint16_t (*available)(const ring_buffer_instance_t *rb);
    uint16_t (*free_space)(const ring_buffer_instance_t *rb);
    bool (*is_empty)(const ring_buffer_instance_t *rb);
    bool (*is_full)(const ring_buffer_instance_t *rb);
    void (*clear)(ring_buffer_instance_t *rb);
};

/* Internal functions for strategy implementations ------------------------------*/

/**
 * @brief 验证句柄有效性
 * @param handle 缓冲区句柄
 * @return 成功返回实例指针，失败返回 NULL
 */
ring_buffer_instance_t* ring_buffer_validate_handle(ring_buffer_handle_t handle);

/**
 * @brief 计算可读数据量（内部辅助函数）
 */
static inline uint16_t rb_available_internal(const ring_buffer_instance_t *rb)
{
    uint16_t head = rb->head;
    uint16_t tail = rb->tail;
    
    if (head >= tail) {
        return head - tail;
    } else {
        return rb->size - tail + head;
    }
}

/**
 * @brief 计算剩余空间（内部辅助函数）
 */
static inline uint16_t rb_free_space_internal(const ring_buffer_instance_t *rb)
{
    return rb->size - 1 - rb_available_internal(rb);
}

/* External strategy implementations --------------------------------------------*/

#if RING_BUFFER_ENABLE_LOCKFREE
extern const ring_buffer_ops_t ring_buffer_lockfree_ops;
#endif

#if RING_BUFFER_ENABLE_DISABLE_IRQ
extern const ring_buffer_ops_t ring_buffer_disable_irq_ops;
#endif

#if RING_BUFFER_ENABLE_MUTEX
extern const ring_buffer_ops_t ring_buffer_mutex_ops;
extern bool ring_buffer_mutex_init(ring_buffer_instance_t *rb);
extern void ring_buffer_mutex_deinit(ring_buffer_instance_t *rb);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __RING_BUFFER_INTERNAL_H */
