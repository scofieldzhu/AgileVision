/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: data_buffer.h
 *   Copyright (c) 2023-2024 scofieldzhu
 *
 *   MIT License
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */

#ifndef __agile_vision_core_data_buffer_h__
#define __agile_vision_core_data_buffer_h__

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include "agile_vision/core/data_spec.h"

namespace agv::core {

    /// @brief 图像像素持久化策略。
    enum class ImagePayloadPolicy : uint8_t
    {
        kMetadataOnly = 0,   // 只存元数据（拓扑帧默认行为）
        kEmbedPixels = 1     // 显式把像素写入独立缓冲
    };

    class DataBuffer;

    /// @brief 数据缓冲的只读值快照。构造时拷贝源缓冲，之后与源解耦，
    /// 可安全跨阶段持有；所有取值接口返回值而非裸指针，避免悬垂。
    class AGV_CORE_API DataBufferSnapshot
    {
    public:
        uint64_t version()const{ return version_; }
        size_t valueSize()const{ return value_size_; }
        const DataSpec& dataSpec()const{ return ds_; }
        std::optional<int> getIntValue(size_t idx = 0)const;
        std::optional<float> getFloatValue(size_t idx = 0)const;
        std::optional<bool> getBoolValue(size_t idx = 0)const;
        /// @brief 借用视图（不保活像素）；跨阶段请使用 getImageHandle()。
        [[deprecated("Borrowed pixels; use getImageHandle()")]] std::optional<ImageData> getImageValue(size_t idx = 0)const;
        /// @brief 自持有像素所有权的图像句柄；owner 与 ImageData 在同一读锁内取出。
        std::optional<ImageHandle> getImageHandle(size_t idx = 0)const;
        std::optional<std::string> getStringValue(size_t idx = 0)const;
        std::optional<ByteBuffer> getBytesValue(size_t idx = 0)const;
        explicit DataBufferSnapshot(const DataBuffer& src);
    private:
        DataSpec ds_;
        ByteBuffer fundamental_bytes_;
        MultiByteBuffers bytes_table_;
        std::vector<std::shared_ptr<void>> image_owners_;
        size_t value_size_ = 0;
        uint64_t version_ = 0;
    };

    class AGV_CORE_API DataBuffer
    {
    public:
        ByteBuffer serializeToBytes()const;
        size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 按策略序列化图像像素：kMetadataOnly 返回空，kEmbedPixels 返回带版本头的像素块。
        ByteBuffer serializeImagePixels(ImagePayloadPolicy policy = ImagePayloadPolicy::kEmbedPixels) const;
        /// @brief 从 serializeImagePixels 的缓冲恢复像素（写回描述、平面与 owner）；返回消费字节数。
        size_t loadImagePixels(ConsBytePtr buffer, size_t size);
        DataSpec dataSpec()const;
        size_t valueSize()const;
        bool isFixedSize()const{ return ds_.isStaticArray(); }
        bool isDynamicSize()const{ return !isFixedSize(); }
        bool resize(size_t number);
        void erase(size_t idx);
        void setIntValue(int v, size_t idx = 0);
        void setIntValue(const int* vp, size_t size);
        std::optional<int> getIntValue(size_t idx = 0)const;
        /// @brief 借用内部存储指针（不持锁、不保证生命周期）；优先 getIntValue()/snapshot()。
        [[deprecated("Borrowed int pointer; use getIntValue() or snapshot()")]] int* getIntPointer();
        [[deprecated("Borrowed int pointer; use getIntValue() or snapshot()")]] const int* getIntPointer()const;
        void setFloatValue(float v, size_t idx = 0);
        void setFloatValue(const float* v, size_t size);
        std::optional<float> getFloatValue(size_t idx = 0)const;
        /// @brief 借用内部存储指针（不持锁、不保证生命周期）；优先 getFloatValue()/snapshot()。
        [[deprecated("Borrowed float pointer; use getFloatValue() or snapshot()")]] float* getFloatPointer();
        [[deprecated("Borrowed float pointer; use getFloatValue() or snapshot()")]] const float* getFloatPointer()const;
        void setBoolValue(bool v, size_t idx = 0);
        std::optional<bool> getBoolValue(size_t idx = 0)const;
        /// @brief 借用内部存储指针（不持锁、不保证生命周期）；优先 getBoolValue()/snapshot()。
        [[deprecated("Borrowed bool pointer; use getBoolValue() or snapshot()")]] bool* getBoolPointer();
        [[deprecated("Borrowed bool pointer; use getBoolValue() or snapshot()")]] const bool* getBoolPointer()const;
        void setImageValue(const ImageData& v, size_t idx = 0);
        /// @brief 带所有者的设置：owner 让像素在本 Buffer 及快照存活期间保持有效（用于跨阶段共享）。
        void setImageValue(const ImageData& v, std::shared_ptr<void> owner, size_t idx = 0);
        /// @brief 设置自持有所有权的图像句柄（等价于传入 image() 与 owner()）。
        void setImageValue(const ImageHandle& v, size_t idx = 0);
        /// @brief 借用视图（不保活像素）；跨阶段请使用 getImageHandle()。
        [[deprecated("Borrowed pixels; use getImageHandle()")]] std::optional<ImageData> getImageValue(size_t idx = 0)const;
        /// @brief 自持有像素所有权的图像句柄；owner 与 ImageData 在同一读锁内取出。
        std::optional<ImageHandle> getImageHandle(size_t idx = 0)const;
        /// @brief 借用内部 ImageData 视图（不持锁）；像素所有权请用 getImageHandle()。
        [[deprecated("Borrowed ImageData view; use getImageHandle()")]] ImageData* getImagePointer();
        [[deprecated("Borrowed ImageData view; use getImageHandle()")]] const ImageData* getImagePointer()const;
        void setStringValue(const char* s, size_t idx = 0);
        void setStringValue(const MultiStrings& strs);
        /// @brief 借用内部 NUL 结尾字符串（不持锁）；跨线程/跨阶段请用 getStringValueCopy()。
        [[deprecated("Borrowed C-string; use getStringValueCopy() or snapshot()")]] const char* getStringValue(size_t idx = 0)const;
        /// @brief 复制字符串值；未写入的槽位返回 nullopt。
        std::optional<std::string> getStringValueCopy(size_t idx = 0)const;
        MultiStrings getAllStringValues()const;
        void setBytesValue(const Byte* bytes, size_t byte_size, size_t idx = 0);
        std::optional<ByteBuffer> getBytesValue(size_t idx = 0)const;
        /// @brief 返回内部字节表引用（不持锁）；优先 getBytesValue()/getAllBytesValuesCopy()。
        [[deprecated("Borrowed bytes table reference; use getBytesValue() or getAllBytesValuesCopy()")]] const MultiByteBuffers& getAllBytesValues()const;
        /// @brief 在共享锁内复制全部字节表元素。
        MultiByteBuffers getAllBytesValuesCopy()const;
        void updateModifyTime(Time t);
        Time lastModifyTime()const;
        /// @brief 当前数据版本；每次成功写入递增，可用于判断上游是否已更新。
        uint64_t version()const{ return version_.load(std::memory_order_relaxed); }
        /// @brief 在锁内取一份值语义快照；适合跨阶段持有。
        DataBufferSnapshot snapshot()const;
        explicit DataBuffer(const DataSpec& data_spec);
        ~DataBuffer();

    private:
        friend class DataBufferSnapshot;
        // 内部辅助，调用方须已持有 io_mutex_。
        size_t getSize()const;
        DataSpec ds_;
        ByteBuffer fundamental_bytes_;
        MultiByteBuffers bytes_table_;
        std::vector<std::shared_ptr<void>> image_owners_;
        size_t value_size_ = 0;
        Time last_modify_time_ = 0;
        std::atomic_uint64_t version_{0};
        mutable std::shared_mutex io_mutex_;
    };

}

#endif