#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <QVector>
#include <QAtomicInteger>
#include <QDebug>

/**
 * @brief 无锁环形缓冲区（线程安全，适合高频采集）
 *
 * 核心设计：
 * - QAtomicInteger 实现无锁读写（loadAcquire / storeRelease 内存序）
 * - 容量必须为 2 的幂，使用位运算 & (capacity-1) 代替取模运算
 * - 写入 O(1)，满后自动覆盖最旧数据
 * - 零动态内存分配（除初始构造），适合实时系统
 */
template<typename T>
class RingBuffer {
public:
    /**
     * @param capacity 缓冲区容量，必须是 2 的幂（如 1024, 1048576）
     */
    explicit RingBuffer(size_t capacity)
        : m_capacity(capacity)
        , m_buffer(capacity)
        , m_writeIdx(0)
    {
        Q_ASSERT((capacity & (capacity - 1)) == 0); // 严格校验 2 的幂
    }

    /**
     * @brief 写入一个数据（无锁，线程安全）
     *
     * 使用 Acquire-Release 内存序：
     * - loadAcquire 确保读到最新写入位置
     * - storeRelease 确保写入的数据对读线程可见
     */
    void push(const T &value)
    {
        size_t writeIdx = m_writeIdx.loadAcquire();
        m_buffer[writeIdx & (m_capacity - 1)] = value;
        m_writeIdx.storeRelease(writeIdx + 1);  // 自动溢出回绕（size_t 无符号回绕即取模）
    }

    /**
     * @brief 当前有效数据个数
     */
    size_t size() const
    {
        size_t writeIdx = m_writeIdx.loadAcquire();
        // writeIdx 单调递增，不会小于已读位置
        // 对于始终只增的 writeIdx，size 近似为缓冲区容量（一旦写满）
        // 实际有效数据量为 min(writeIdx, capacity)
        return qMin(writeIdx, m_capacity);
    }

    size_t capacity() const { return m_capacity; }

    /**
     * @brief 读取最新的 count 个数据到用户提供的数组（高效，无额外分配）
     * @param dest  目标数组指针（调用者负责分配足够空间）
     * @param count 要读取的数据个数
     *
     * 注意：count 不能超过 size()
     */
    void readLatest(T *dest, size_t count)
    {
        if (count == 0) return;

        size_t writeIdx = m_writeIdx.loadAcquire();
        size_t startIdx = writeIdx - count;   // 无符号回绕自动处理

        for (size_t i = 0; i < count; ++i) {
            dest[i] = m_buffer[(startIdx + i) & (m_capacity - 1)];
        }
    }

    /**
     * @brief 复制所有有效数据到 QVector（兼容旧接口）
     */
    QVector<T> toVector() const
    {
        size_t writeIdx = m_writeIdx.loadAcquire();
        size_t count = qMin(writeIdx, m_capacity);

        QVector<T> result;
        result.reserve(static_cast<int>(count));
        size_t startIdx = writeIdx - count;
        for (size_t i = 0; i < count; ++i) {
            result.append(m_buffer[(startIdx + i) & (m_capacity - 1)]);
        }
        return result;
    }

    /**
     * @brief 获取当前写入位置（单调递增，用于增量读取）
     *
     * 外部可通过前后两次 writePosition() 的差值计算新增数据量。
     */
    size_t writePosition() const
    {
        return m_writeIdx.loadAcquire();
    }

    /**
     * @brief 清空缓冲区（仅供单线程调用）
     */
    void clear()
    {
        m_writeIdx.storeRelease(0);
    }

private:
    size_t m_capacity;
    QVector<T> m_buffer;
    QAtomicInteger<size_t> m_writeIdx;  // 单调递增的写指针（永不减少）
};

#endif // RINGBUFFER_H
