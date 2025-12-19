/**
 * @file    ring_buffer_test.c
 * @brief   环形缓冲区单元测试（基于句柄设计）
 * @author  CRITTY.熙影
 * @date    2024-12-27
 * @note    编译命令（Linux/macOS）：
 *          gcc -o test ring_buffer_test.c ring_buffer.c ring_buffer_lockfree.c \
 *              -I. -DRING_BUFFER_DEBUG -Wall -Wextra
 */

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "ring_buffer.h"

/* Test framework macros -----------------------------------------------------*/
#define TEST_ASSERT(cond, msg) do { \
    if (!(cond)) { \
        printf("? FAILED: %s\n", msg); \
        return false; \
    } \
} while(0)

#define RUN_TEST(test_func) do { \
    printf("Testing: %s ... ", #test_func); \
    if (test_func()) { \
        printf("? PASSED\n"); \
        tests_passed++; \
    } else { \
        tests_failed++; \
    } \
    tests_total++; \
} while(0)

static int tests_total = 0;
static int tests_passed = 0;
static int tests_failed = 0;

/* Test functions ------------------------------------------------------------*/

static bool test_version_info(void)
{
    const char *version = ring_buffer_get_version();
    TEST_ASSERT(version != NULL, "Version string is NULL");
    TEST_ASSERT(strcmp(version, "4.0.0") == 0, "Version mismatch");
    return true;
}

static bool test_create_destroy(void)
{
    static uint8_t buf[64];
    
    /* 正常创建 */
    ring_buffer_handle_t h = ring_buffer_create(buf, 64, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Failed to create buffer");
    
    /* 销毁 */
    ring_buffer_destroy(h);
    
    /* NULL 参数 */
    h = ring_buffer_create(NULL, 64, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h == NULL, "Should fail with NULL buffer");
    
    /* 尺寸过小 */
    h = ring_buffer_create(buf, 1, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h == NULL, "Should fail with size < MIN_SIZE");
    
    return true;
}

static bool test_handle_pool_exhaustion(void)
{
    static uint8_t bufs[RING_BUFFER_MAX_INSTANCES][16];
    ring_buffer_handle_t handles[RING_BUFFER_MAX_INSTANCES + 1];
    
    /* 分配到池耗尽 */
    for (int i = 0; i < RING_BUFFER_MAX_INSTANCES; i++) {
        handles[i] = ring_buffer_create(bufs[i], 16, RING_BUFFER_TYPE_LOCKFREE);
        TEST_ASSERT(handles[i] != NULL, "Should allocate handle");
    }
    
    /* 池已满，应失败 */
    static uint8_t extra_buf[16];
    handles[RING_BUFFER_MAX_INSTANCES] = ring_buffer_create(extra_buf, 16, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(handles[RING_BUFFER_MAX_INSTANCES] == NULL, "Should fail when pool exhausted");
    
    /* 释放一个后可再分配 */
    ring_buffer_destroy(handles[0]);
    handles[0] = ring_buffer_create(bufs[0], 16, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(handles[0] != NULL, "Should succeed after freeing");
    
    /* 清理 */
    for (int i = 0; i < RING_BUFFER_MAX_INSTANCES; i++) {
        ring_buffer_destroy(handles[i]);
    }
    
    return true;
}

static bool test_single_byte_write_read(void)
{
    static uint8_t buf[16];
    ring_buffer_handle_t h = ring_buffer_create(buf, 16, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Create failed");
    
    /* 写入 */
    TEST_ASSERT(ring_buffer_write(h, 0xAA) == true, "Write failed");
    TEST_ASSERT(ring_buffer_write(h, 0xBB) == true, "Write failed");
    
    /* 读取 */
    uint8_t data;
    TEST_ASSERT(ring_buffer_read(h, &data) == true, "Read failed");
    TEST_ASSERT(data == 0xAA, "Data mismatch");
    
    TEST_ASSERT(ring_buffer_read(h, &data) == true, "Read failed");
    TEST_ASSERT(data == 0xBB, "Data mismatch");
    
    /* 读空 */
    TEST_ASSERT(ring_buffer_read(h, &data) == false, "Should fail on empty");
    
    ring_buffer_destroy(h);
    return true;
}

static bool test_multi_byte_write_read(void)
{
    static uint8_t buf[32];
    ring_buffer_handle_t h = ring_buffer_create(buf, 32, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Create failed");
    
    uint8_t write_data[] = {1, 2, 3, 4, 5};
    uint16_t written = ring_buffer_write_multi(h, write_data, 5);
    TEST_ASSERT(written == 5, "Write count mismatch");
    
    uint8_t read_data[5];
    uint16_t read = ring_buffer_read_multi(h, read_data, 5);
    TEST_ASSERT(read == 5, "Read count mismatch");
    TEST_ASSERT(memcmp(read_data, write_data, 5) == 0, "Data mismatch");
    
    ring_buffer_destroy(h);
    return true;
}

static bool test_wrap_around(void)
{
    static uint8_t buf[8];
    ring_buffer_handle_t h = ring_buffer_create(buf, 8, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Create failed");
    
    /* 写满（size-1 = 7 个字节）*/
    uint8_t data1[] = {1, 2, 3, 4, 5, 6, 7};
    TEST_ASSERT(ring_buffer_write_multi(h, data1, 7) == 7, "Write failed");
    
    /* 读取 4 个 */
    uint8_t read_buf[4];
    TEST_ASSERT(ring_buffer_read_multi(h, read_buf, 4) == 4, "Read failed");
    
    /* 再写 4 个（触发环绕）*/
    uint8_t data2[] = {8, 9, 10, 11};
    TEST_ASSERT(ring_buffer_write_multi(h, data2, 4) == 4, "Write failed");
    
    /* 读取剩余 7 个 */
    uint8_t final[7];
    TEST_ASSERT(ring_buffer_read_multi(h, final, 7) == 7, "Read failed");
    TEST_ASSERT(final[0] == 5 && final[6] == 11, "Wrap data error");
    
    ring_buffer_destroy(h);
    return true;
}

static bool test_full_empty_states(void)
{
    static uint8_t buf[8];
    ring_buffer_handle_t h = ring_buffer_create(buf, 8, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Create failed");
    
    /* 初始为空 */
    TEST_ASSERT(ring_buffer_is_empty(h) == true, "Should be empty");
    TEST_ASSERT(ring_buffer_is_full(h) == false, "Should not be full");
    TEST_ASSERT(ring_buffer_available(h) == 0, "Available should be 0");
    TEST_ASSERT(ring_buffer_free_space(h) == 7, "Free space should be size-1");
    
    /* 写满 */
    uint8_t data[7] = {0};
    ring_buffer_write_multi(h, data, 7);
    TEST_ASSERT(ring_buffer_is_full(h) == true, "Should be full");
    TEST_ASSERT(ring_buffer_is_empty(h) == false, "Should not be empty");
    
    /* 清空 */
    ring_buffer_clear(h);
    TEST_ASSERT(ring_buffer_is_empty(h) == true, "Should be empty after clear");
    
    ring_buffer_destroy(h);
    return true;
}

static bool test_partial_write_read(void)
{
    static uint8_t buf[8];
    ring_buffer_handle_t h = ring_buffer_create(buf, 8, RING_BUFFER_TYPE_LOCKFREE);
    TEST_ASSERT(h != NULL, "Create failed");
    
    /* 写 5 个 */
    uint8_t data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    uint16_t written = ring_buffer_write_multi(h, data, 10);
    TEST_ASSERT(written == 7, "Should write 7 (size-1)");
    
    /* 读 10 个（实际只有 7 个）*/
    uint8_t read_buf[10];
    uint16_t read = ring_buffer_read_multi(h, read_buf, 10);
    TEST_ASSERT(read == 7, "Should read 7");
    
    ring_buffer_destroy(h);
    return true;
}

static bool test_invalid_handle_operations(void)
{
    uint8_t data;
    
    /* NULL 句柄 */
    TEST_ASSERT(ring_buffer_write(NULL, 0xAA) == false, "Should fail with NULL handle");
    TEST_ASSERT(ring_buffer_read(NULL, &data) == false, "Should fail with NULL handle");
    TEST_ASSERT(ring_buffer_available(NULL) == 0, "Should return 0 for NULL handle");
    
    /* 已销毁的句柄 */
    static uint8_t buf[16];
    ring_buffer_handle_t h = ring_buffer_create(buf, 16, RING_BUFFER_TYPE_LOCKFREE);
    ring_buffer_destroy(h);
    
    TEST_ASSERT(ring_buffer_write(h, 0xAA) == false, "Should fail with destroyed handle");
    
    return true;
}

/* Custom strategy test ------------------------------------------------------*/

static bool custom_write_called = false;

static bool custom_write(ring_buffer_handle_t handle, uint8_t data)
{
    custom_write_called = true;
    return ring_buffer_write(handle, data);
}

static bool custom_read(ring_buffer_handle_t handle, uint8_t *data)
{
    return ring_buffer_read(handle, data);
}

static uint16_t custom_write_multi(ring_buffer_handle_t handle, const uint8_t *data, uint16_t len)
{
    return ring_buffer_write_multi(handle, data, len);
}

static uint16_t custom_read_multi(ring_buffer_handle_t handle, uint8_t *data, uint16_t len)
{
    return ring_buffer_read_multi(handle, data, len);
}

static uint16_t custom_available(ring_buffer_handle_t handle)
{
    return ring_buffer_available(handle);
}

static uint16_t custom_free_space(ring_buffer_handle_t handle)
{
    return ring_buffer_free_space(handle);
}

static bool custom_is_empty(ring_buffer_handle_t handle)
{
    return ring_buffer_is_empty(handle);
}

static bool custom_is_full(ring_buffer_handle_t handle)
{
    return ring_buffer_is_full(handle);
}

static void custom_clear(ring_buffer_handle_t handle)
{
    ring_buffer_clear(handle);
}

static bool test_custom_strategy(void)
{
    /* 定义自定义策略类型 */
    const ring_buffer_type_t MY_CUSTOM_TYPE = (ring_buffer_type_t)(RING_BUFFER_TYPE_CUSTOM_BASE + 0);
    
    /* 注册自定义策略 */
    bool registered = ring_buffer_register_custom_ops(
        MY_CUSTOM_TYPE,
        custom_write,
        custom_read,
        custom_write_multi,
        custom_read_multi,
        custom_available,
        custom_free_space,
        custom_is_empty,
        custom_is_full,
        custom_clear
    );
    TEST_ASSERT(registered == true, "Custom ops registration failed");
    
    /* 使用自定义策略 */
    static uint8_t buf[16];
    ring_buffer_handle_t h = ring_buffer_create(buf, 16, MY_CUSTOM_TYPE);
    TEST_ASSERT(h != NULL, "Create with custom type failed");
    
    custom_write_called = false;
    ring_buffer_write(h, 0xAA);
    TEST_ASSERT(custom_write_called == true, "Custom write not called");
    
    ring_buffer_destroy(h);
    return true;
}

/* Main test runner ----------------------------------------------------------*/

int main(void)
{
    printf("========================================\n");
    printf("  Ring Buffer Unit Tests (Handle-based)\n");
    printf("  Component Version: %s\n", ring_buffer_get_version());
    printf("  Max Instances: %d\n", RING_BUFFER_MAX_INSTANCES);
    printf("========================================\n\n");
    
    RUN_TEST(test_version_info);
    RUN_TEST(test_create_destroy);
    RUN_TEST(test_handle_pool_exhaustion);
    RUN_TEST(test_single_byte_write_read);
    RUN_TEST(test_multi_byte_write_read);
    RUN_TEST(test_wrap_around);
    RUN_TEST(test_full_empty_states);
    RUN_TEST(test_partial_write_read);
    RUN_TEST(test_invalid_handle_operations);
    RUN_TEST(test_custom_strategy);
    
    printf("\n========================================\n");
    printf("  Test Summary\n");
    printf("========================================\n");
    printf("Total:  %d\n", tests_total);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("========================================\n\n");
    
    if (tests_failed == 0) {
        printf("? All tests passed!\n");
        return 0;
    } else {
        printf("? Some tests failed!\n");
        return 1;
    }
}
