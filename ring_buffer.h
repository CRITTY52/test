/**
 * @file    ring_buffer.h
 * @brief   环形缓冲区公共接口（基于句柄的不透明指针设计）
 * @author  CRITTY.熙影
 * @date    2024-12-27
 * @version V4.0.0
 */
 
#ifndef __RING_BUFFER_H
#define __RING_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ---------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include "ring_buffer_config.h"

/* Exported types ---------------------------------------------------------------*/

/**
 * @brief 环形缓冲区句柄（不透明指针）
 * @note 用户无需关心内部结构，仅通过句柄操作
 */
typedef struct ring_buffer_instance* ring_buffer_handle_t;

/**
 * @brief 线程安全策略枚举
 */
typedef enum {
    RING_BUFFER_TYPE_LOCKFREE = 0,   /**< 无锁模式（SPSC）*/
    RING_BUFFER_TYPE_DISABLE_IRQ,    /**< 关中断模式（裸机）*/
    RING_BUFFER_TYPE_MUTEX,          /**< 互斥锁模式（RTOS）*/
    RING_BUFFER_TYPE_CUSTOM_BASE     /**< 自定义策略起始值 */
} ring_buffer_type_t;

#if RING_BUFFER_ENABLE_STATISTICS
/**
 * @brief 统计信息结构体
 */
typedef struct {
    uint32_t write_count;      /**< 写入次数 */
    uint32_t read_count;       /**< 读取次数 */
    uint32_t overflow_count;   /**< 溢出次数 */
} ring_buffer_stats_t;
#endif

/* Exported functions -----------------------------------------------------------*/

/**
 * @brief 获取组件版本号
 * @return 版本字符串（如 "4.0.0"）
 */
const char* ring_buffer_get_version(void);

/**
 * @brief 创建环形缓冲区实例
 * @param buffer 数据存储空间指针（用户分配，静态或全局）
 * @param size   缓冲区大小（字节，必须 >= 2）
 * @param type   线程安全策略
 * @return 成功返回有效句柄，失败返回 NULL
 * @note 
 *  - 实际可用容量 = size - 1
 *  - 最多支持 RING_BUFFER_MAX_INSTANCES 个实例
 *  - 互斥锁模式可能因 RTOS 资源不足而失败
 * @warning buffer 必须在句柄生命周期内保持有效
 */
ring_buffer_handle_t ring_buffer_create(
    uint8_t *buffer,
    uint16_t size,
    ring_buffer_type_t type
);

/**
 * @brief 销毁环形缓冲区实例
 * @param handle 缓冲区句柄
 * @note 
 *  - 释放句柄资源，归还到句柄池
 *  - 互斥锁模式会删除互斥锁
 *  - 不会释放 buffer 内存（由用户管理）
 *  - NULL 句柄安全
 */
void ring_buffer_destroy(ring_buffer_handle_t handle);

/**
 * @brief 注册自定义策略
 * @param type 策略类型（>= RING_BUFFER_TYPE_CUSTOM_BASE）
 * @param write_func 写单字节函数指针
 * @param read_func 读单字节函数指针
 * @param write_multi_func 批量写函数指针
 * @param read_multi_func 批量读函数指针
 * @param available_func 可读数据量查询函数指针
 * @param free_space_func 剩余空间查询函数指针
 * @param is_empty_func 判空函数指针
 * @param is_full_func 判满函数指针
 * @param clear_func 清空函数指针
 * @return true=成功, false=失败
 * @note 
 *  - 所有函数指针必须非 NULL
 *  - 注册后策略永久有效
 *  - 最多支持 RING_BUFFER_MAX_CUSTOM_OPS 个自定义策略
 */
bool ring_buffer_register_custom_ops(
    ring_buffer_type_t type,
    bool (*write_func)(ring_buffer_handle_t, uint8_t),
    bool (*read_func)(ring_buffer_handle_t, uint8_t*),
    uint16_t (*write_multi_func)(ring_buffer_handle_t, const uint8_t*, uint16_t),
    uint16_t (*read_multi_func)(ring_buffer_handle_t, uint8_t*, uint16_t),
    uint16_t (*available_func)(ring_buffer_handle_t),
    uint16_t (*free_space_func)(ring_buffer_handle_t),
    bool (*is_empty_func)(ring_buffer_handle_t),
    bool (*is_full_func)(ring_buffer_handle_t),
    void (*clear_func)(ring_buffer_handle_t)
);

/**
 * @brief 写入单个字节
 * @param handle 缓冲区句柄
 * @param data   待写入的字节
 * @return true=成功, false=缓冲区已满或句柄无效
 */
bool ring_buffer_write(ring_buffer_handle_t handle, uint8_t data);

/**
 * @brief 读取单个字节
 * @param handle 缓冲区句柄
 * @param data   读取数据存放地址
 * @return true=成功, false=缓冲区为空或句柄无效
 */
bool ring_buffer_read(ring_buffer_handle_t handle, uint8_t *data);

/**
 * @brief 批量写入数据
 * @param handle 缓冲区句柄
 * @param data   待写入的数据指针
 * @param len    待写入的字节数
 * @return 实际写入的字节数（0 表示句柄无效或缓冲区已满）
 */
uint16_t ring_buffer_write_multi(ring_buffer_handle_t handle, const uint8_t *data, uint16_t len);

/**
 * @brief 批量读取数据
 * @param handle 缓冲区句柄
 * @param data   读取数据存放地址
 * @param len    期望读取的字节数
 * @return 实际读取的字节数（0 表示句柄无效或缓冲区为空）
 */
uint16_t ring_buffer_read_multi(ring_buffer_handle_t handle, uint8_t *data, uint16_t len);

/**
 * @brief 查询可读数据量
 * @param handle 缓冲区句柄
 * @return 可读字节数（句柄无效返回 0）
 */
uint16_t ring_buffer_available(ring_buffer_handle_t handle);

/**
 * @brief 查询剩余空间
 * @param handle 缓冲区句柄
 * @return 剩余可写字节数（句柄无效返回 0）
 */
uint16_t ring_buffer_free_space(ring_buffer_handle_t handle);

/**
 * @brief 判断缓冲区是否为空
 * @param handle 缓冲区句柄
 * @return true=空或句柄无效, false=非空
 */
bool ring_buffer_is_empty(ring_buffer_handle_t handle);

/**
 * @brief 判断缓冲区是否已满
 * @param handle 缓冲区句柄
 * @return true=满, false=未满或句柄无效
 */
bool ring_buffer_is_full(ring_buffer_handle_t handle);

/**
 * @brief 清空缓冲区
 * @param handle 缓冲区句柄
 * @note 仅重置读写指针，不清除实际数据
 */
void ring_buffer_clear(ring_buffer_handle_t handle);

#if RING_BUFFER_ENABLE_STATISTICS
/**
 * @brief 获取统计信息
 * @param handle 缓冲区句柄
 * @param stats  统计信息存放地址
 * @return true=成功, false=句柄无效
 */
bool ring_buffer_get_stats(ring_buffer_handle_t handle, ring_buffer_stats_t *stats);

/**
 * @brief 重置统计信息
 * @param handle 缓冲区句柄
 */
void ring_buffer_reset_stats(ring_buffer_handle_t handle);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __RING_BUFFER_H */
