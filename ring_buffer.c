/**
 * @file    ring_buffer.c
 * @brief   环形缓冲区句柄管理层（基于数组+空闲链表）
 * @author  CRITTY.熙影
 * @date    2024-12-27
 */

#include "ring_buffer.h"
#include "ring_buffer_internal.h"

/* Private types -------------------------------------------------------------*/

/**
 * @brief 句柄池节点（嵌入式自由链表）
 */
typedef struct {
    ring_buffer_instance_t instance;    /**< 缓冲区实例 */
    uint8_t next_free_index;            /**< 下一个空闲节点索引（0xFF表示无效）*/
} handle_pool_node_t;

/**
 * @brief 自定义策略注册项
 */
typedef struct {
    ring_buffer_type_t type;
    ring_buffer_ops_t ops;
    bool is_used;
} custom_ops_entry_t;

/* Private variables ---------------------------------------------------------*/

/** 句柄池（数组存储）*/
static handle_pool_node_t handle_pool[RING_BUFFER_MAX_INSTANCES];

/** 空闲链表头索引（0xFF 表示链表为空）*/
static uint8_t free_list_head = 0;

/** 句柄池初始化标志 */
static bool pool_initialized = false;

/** 自定义策略注册表 */
static custom_ops_entry_t custom_ops_registry[RING_BUFFER_MAX_CUSTOM_OPS];

/* Private functions ---------------------------------------------------------*/

/**
 * @brief 初始化句柄池（首次调用时自动执行）
 */
static void handle_pool_init(void)
{
    if (pool_initialized) {
        return;
    }
    
    /* 构建空闲链表：0 -> 1 -> 2 -> ... -> (MAX-1) -> 0xFF */
    for (uint8_t i = 0; i < RING_BUFFER_MAX_INSTANCES; i++) {
        handle_pool[i].instance.is_used = false;
        handle_pool[i].next_free_index = (i < RING_BUFFER_MAX_INSTANCES - 1) ? (i + 1) : 0xFF;
    }
    
    free_list_head = 0;
    
    /* 初始化自定义策略注册表 */
    for (uint8_t i = 0; i < RING_BUFFER_MAX_CUSTOM_OPS; i++) {
        custom_ops_registry[i].is_used = false;
    }
    
    pool_initialized = true;
    RB_LOG_INFO("Handle pool initialized (%u instances)", RING_BUFFER_MAX_INSTANCES);
}

/**
 * @brief 从空闲链表分配句柄
 * @return 成功返回实例指针，失败返回 NULL
 */
static ring_buffer_instance_t* handle_pool_alloc(void)
{
    if (free_list_head == 0xFF) {
        RB_LOG_ERROR("Handle pool exhausted");
        return NULL;
    }
    
    /* 从链表头取出节点 */
    uint8_t alloc_index = free_list_head;
    free_list_head = handle_pool[alloc_index].next_free_index;
    
    /* 标记为已使用 */
    ring_buffer_instance_t *inst = &handle_pool[alloc_index].instance;
    inst->is_used = true;
    
    RB_LOG_INFO("Handle allocated (index=%u)", alloc_index);
    return inst;
}

/**
 * @brief 释放句柄回空闲链表
 * @param inst 实例指针
 */
static void handle_pool_free(ring_buffer_instance_t *inst)
{
    if (!inst || !inst->is_used) {
        RB_LOG_ERROR("Invalid instance to free");
        return;
    }
    
    /* 计算节点索引 */
    uint8_t node_index = ((uint8_t*)inst - (uint8_t*)handle_pool) / sizeof(handle_pool_node_t);
    
    if (node_index >= RING_BUFFER_MAX_INSTANCES) {
        RB_LOG_ERROR("Instance pointer out of pool range");
        return;
    }
    
    /* 清空实例数据 */
    inst->buffer = NULL;
    inst->size = 0;
    inst->head = 0;
    inst->tail = 0;
    inst->lock = NULL;
    inst->ops = NULL;
    inst->is_used = false;
    
    /* 插入链表头 */
    handle_pool[node_index].next_free_index = free_list_head;
    free_list_head = node_index;
    
    RB_LOG_INFO("Handle freed (index=%u)", node_index);
}

/**
 * @brief 查找自定义策略
 */
static const ring_buffer_ops_t* find_custom_ops(ring_buffer_type_t type)
{
    for (uint8_t i = 0; i < RING_BUFFER_MAX_CUSTOM_OPS; i++) {
        if (custom_ops_registry[i].is_used && custom_ops_registry[i].type == type) {
            return &custom_ops_registry[i].ops;
        }
    }
    return NULL;
}

/**
 * @brief 通用实例初始化
 */
static bool instance_init_common(ring_buffer_instance_t *inst, uint8_t *buffer, uint16_t size)
{
    if (!buffer) {
        RB_LOG_ERROR("buffer is NULL");
        return false;
    }
    
    if (size < RING_BUFFER_MIN_SIZE) {
        RB_LOG_ERROR("size=%u < MIN_SIZE=%u", size, RING_BUFFER_MIN_SIZE);
        return false;
    }
    
    inst->buffer = buffer;
    inst->size = size;
    inst->head = 0;
    inst->tail = 0;
    inst->lock = NULL;
    inst->ops = NULL;
    
#if RING_BUFFER_ENABLE_STATISTICS
    inst->stats.write_count = 0;
    inst->stats.read_count = 0;
    inst->stats.overflow_count = 0;
#endif
    
    return true;
}

/* Exported functions --------------------------------------------------------*/

const char* ring_buffer_get_version(void)
{
    return RING_BUFFER_VERSION_STRING;
}

ring_buffer_handle_t ring_buffer_create(
    uint8_t *buffer,
    uint16_t size,
    ring_buffer_type_t type)
{
    /* 懒加载初始化 */
    if (!pool_initialized) {
        handle_pool_init();
    }
    
    /* 分配句柄 */
    ring_buffer_instance_t *inst = handle_pool_alloc();
    if (!inst) {
        return NULL;
    }
    
    /* 通用初始化 */
    if (!instance_init_common(inst, buffer, size)) {
        handle_pool_free(inst);
        return NULL;
    }
    
    /* 绑定策略 */
    switch (type) {
#if RING_BUFFER_ENABLE_LOCKFREE
        case RING_BUFFER_TYPE_LOCKFREE:
            inst->ops = &ring_buffer_lockfree_ops;
            RB_LOG_INFO("Created lockfree buffer (size=%u)", size);
            break;
#endif
        
#if RING_BUFFER_ENABLE_DISABLE_IRQ
        case RING_BUFFER_TYPE_DISABLE_IRQ:
            inst->ops = &ring_buffer_disable_irq_ops;
            RB_LOG_INFO("Created disable_irq buffer (size=%u)", size);
            break;
#endif
        
#if RING_BUFFER_ENABLE_MUTEX
        case RING_BUFFER_TYPE_MUTEX:
            if (!ring_buffer_mutex_init(inst)) {
                RB_LOG_ERROR("Mutex init failed");
                handle_pool_free(inst);
                return NULL;
            }
            inst->ops = &ring_buffer_mutex_ops;
            RB_LOG_INFO("Created mutex buffer (size=%u)", size);
            break;
#endif
        
        default:
            if (type >= RING_BUFFER_TYPE_CUSTOM_BASE) {
                const ring_buffer_ops_t *custom_ops = find_custom_ops(type);
                if (custom_ops) {
                    inst->ops = custom_ops;
                    RB_LOG_INFO("Created custom buffer (type=%d, size=%u)", type, size);
                    break;
                }
                RB_LOG_ERROR("Custom type %d not registered", type);
            } else {
                RB_LOG_ERROR("Unsupported type %d", type);
            }
            handle_pool_free(inst);
            return NULL;
    }
    
    return (ring_buffer_handle_t)inst;
}

void ring_buffer_destroy(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst) {
        return;
    }
    
#if RING_BUFFER_ENABLE_MUTEX
    if (inst->lock) {
        ring_buffer_mutex_deinit(inst);
    }
#endif
    
    handle_pool_free(inst);
    RB_LOG_INFO("Buffer destroyed");
}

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
    void (*clear_func)(ring_buffer_handle_t))
{
    if (type < RING_BUFFER_TYPE_CUSTOM_BASE) {
        RB_LOG_ERROR("Invalid type %d (must >= %d)", type, RING_BUFFER_TYPE_CUSTOM_BASE);
        return false;
    }
    
    if (!write_func || !read_func || !write_multi_func || !read_multi_func ||
        !available_func || !free_space_func || !is_empty_func || !is_full_func || !clear_func) {
        RB_LOG_ERROR("All function pointers must be non-NULL");
        return false;
    }
    
    /* 查找空闲槽位 */
    for (uint8_t i = 0; i < RING_BUFFER_MAX_CUSTOM_OPS; i++) {
        if (!custom_ops_registry[i].is_used) {
            custom_ops_registry[i].type = type;
            custom_ops_registry[i].ops.write = (bool (*)(ring_buffer_instance_t*, uint8_t))write_func;
            custom_ops_registry[i].ops.read = (bool (*)(ring_buffer_instance_t*, uint8_t*))read_func;
            custom_ops_registry[i].ops.write_multi = (uint16_t (*)(ring_buffer_instance_t*, const uint8_t*, uint16_t))write_multi_func;
            custom_ops_registry[i].ops.read_multi = (uint16_t (*)(ring_buffer_instance_t*, uint8_t*, uint16_t))read_multi_func;
            custom_ops_registry[i].ops.available = (uint16_t (*)(const ring_buffer_instance_t*))available_func;
            custom_ops_registry[i].ops.free_space = (uint16_t (*)(const ring_buffer_instance_t*))free_space_func;
            custom_ops_registry[i].ops.is_empty = (bool (*)(const ring_buffer_instance_t*))is_empty_func;
            custom_ops_registry[i].ops.is_full = (bool (*)(const ring_buffer_instance_t*))is_full_func;
            custom_ops_registry[i].ops.clear = (void (*)(ring_buffer_instance_t*))clear_func;
            custom_ops_registry[i].is_used = true;
            
            RB_LOG_INFO("Registered custom ops (type=%d, slot=%d)", type, i);
            return true;
        }
    }
    
    RB_LOG_ERROR("Custom ops registry full");
    return false;
}

ring_buffer_instance_t* ring_buffer_validate_handle(ring_buffer_handle_t handle)
{
    if (!handle) {
        RB_LOG_ERROR("NULL handle");
        return NULL;
    }
    
    ring_buffer_instance_t *inst = (ring_buffer_instance_t*)handle;
    
    if (!inst->is_used) {
        RB_LOG_ERROR("Handle not in use");
        return NULL;
    }
    
    return inst;
}

/* ==================== 便捷封装 API 实现 ==================== */

bool ring_buffer_write(ring_buffer_handle_t handle, uint8_t data)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->write) {
        return false;
    }
    return inst->ops->write(inst, data);
}

bool ring_buffer_read(ring_buffer_handle_t handle, uint8_t *data)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !data || !inst->ops || !inst->ops->read) {
        return false;
    }
    return inst->ops->read(inst, data);
}

uint16_t ring_buffer_write_multi(ring_buffer_handle_t handle, const uint8_t *data, uint16_t len)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !data || len == 0 || !inst->ops || !inst->ops->write_multi) {
        return 0;
    }
    return inst->ops->write_multi(inst, data, len);
}

uint16_t ring_buffer_read_multi(ring_buffer_handle_t handle, uint8_t *data, uint16_t len)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !data || len == 0 || !inst->ops || !inst->ops->read_multi) {
        return 0;
    }
    return inst->ops->read_multi(inst, data, len);
}

uint16_t ring_buffer_available(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->available) {
        return 0;
    }
    return inst->ops->available(inst);
}

uint16_t ring_buffer_free_space(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->free_space) {
        return 0;
    }
    return inst->ops->free_space(inst);
}

bool ring_buffer_is_empty(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->is_empty) {
        return true;
    }
    return inst->ops->is_empty(inst);
}

bool ring_buffer_is_full(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->is_full) {
        return false;
    }
    return inst->ops->is_full(inst);
}

void ring_buffer_clear(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !inst->ops || !inst->ops->clear) {
        return;
    }
    inst->ops->clear(inst);
}

#if RING_BUFFER_ENABLE_STATISTICS
bool ring_buffer_get_stats(ring_buffer_handle_t handle, ring_buffer_stats_t *stats)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst || !stats) {
        return false;
    }
    *stats = inst->stats;
    return true;
}

void ring_buffer_reset_stats(ring_buffer_handle_t handle)
{
    ring_buffer_instance_t *inst = ring_buffer_validate_handle(handle);
    if (!inst) {
        return;
    }
    inst->stats.write_count = 0;
    inst->stats.read_count = 0;
    inst->stats.overflow_count = 0;
    RB_LOG_INFO("Stats reset");
}
#endif
