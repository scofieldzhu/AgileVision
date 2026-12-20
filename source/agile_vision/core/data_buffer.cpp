/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: data_buffer.cpp  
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

#include "data_buffer.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/vec_proxy.hpp"
#include <algorithm>
#include <cstring>

namespace agv::core {

    namespace{
        using VecByteProxy = agv::VecProxy<Byte>;
        using VecVBPProxy = agv::VecProxy<VecByteProxy>;
        constexpr uint32_t kImagePixelsMagic = 0x49504741;  // "AGPI"

        bool IsFundamentalType(DataType t)
        {
            const bool int_or_float = t == DataType::kInt || t == DataType::kFloat;
            const bool image_or_bool = t == DataType::kImage || t == DataType::kBool;
            return int_or_float || image_or_bool;
        }

        unsigned int GetFundamentalTypeSize(DataType t)
        {
            if(t == DataType::kInt){
                return sizeof(int);
            }
            if(t == DataType::kFloat){
                return sizeof(float);
            }
            if(t == DataType::kImage){
                return sizeof(ImageData);
            }
            if(t == DataType::kBool){
                return sizeof(bool);
            }
            return 0;
        }

        void AppendFundamentalPayload(DataType type, const ByteBuffer& fundamental_bytes, ByteBuffer& out)
        {
            if(!IsFundamentalType(type)){
                return;
            }
            const auto item_size = GetFundamentalTypeSize(type);
            const size_t count = item_size == 0 ? 0 : fundamental_bytes.size() / item_size;
            for(size_t i = 0; i < count; ++i){
                const auto* raw = fundamental_bytes.data() + i * item_size;
                if(type == DataType::kInt){
                    int v = 0;
                    std::memcpy(&v, raw, sizeof(v));
                    agv::detail::WriteScalar(out, v);
                }else if(type == DataType::kFloat){
                    float v = 0.0f;
                    std::memcpy(&v, raw, sizeof(v));
                    agv::detail::WriteScalar(out, v);
                }else if(type == DataType::kImage){
                    ImageData img{};
                    std::memcpy(&img, raw, sizeof(img));
                    // 畸形的 plane_count 不得写出超长记录，clamp 到 [0,3]；0 会被 loader 拒绝。
                    const uint8_t plane_count = std::min<uint8_t>(img.plane_count, 3);
                    agv::detail::WriteU32(out, img.width);
                    agv::detail::WriteU32(out, img.height);
                    agv::detail::WriteU16(out, img.pixel_format);
                    agv::detail::WriteU16(out, img.flags);
                    agv::detail::WriteU8(out, plane_count);
                    agv::detail::WriteU8(out, 0);
                    for(uint8_t p = 0; p < plane_count; ++p){
                        agv::detail::WriteU32(out, img.planes[p].stride);
                        agv::detail::WriteU32(out, img.planes[p].size);
                    }
                }else if(type == DataType::kBool){
                    bool flag = false;
                    std::memcpy(&flag, raw, sizeof(flag));
                    agv::detail::WriteU8(out, flag ? 1 : 0);
                }
            }
        }

        size_t EncodedFundamentalItemSize(DataType type)
        {
            if(type == DataType::kInt || type == DataType::kFloat){
                return 4;
            }
            if(type == DataType::kBool){
                return 1;
            }
            return 0;
        }

        bool ReadFundamentalPayload(DataType type, size_t fundamental_size, ConsBytePtr& cur, size_t& left,
            ByteBuffer& out, std::vector<std::shared_ptr<void>>& image_owners)
        {
            const size_t encoded_item_size = EncodedFundamentalItemSize(type);
            if(encoded_item_size != 0 && fundamental_size % encoded_item_size != 0){
                return false;
            }
            const size_t count = encoded_item_size == 0 ? 0 : fundamental_size / encoded_item_size;
            out.clear();
            if(type == DataType::kInt){
                out.resize(count * sizeof(int), Byte{0});
                for(size_t i = 0; i < count; ++i){
                    int v = 0;
                    if(!agv::detail::ReadScalar(cur, left, v)){
                        return false;
                    }
                    std::memcpy(out.data() + i * sizeof(v), &v, sizeof(v));
                }
            }else if(type == DataType::kFloat){
                out.resize(count * sizeof(float), Byte{0});
                for(size_t i = 0; i < count; ++i){
                    float v = 0.0f;
                    if(!agv::detail::ReadScalar(cur, left, v)){
                        return false;
                    }
                    std::memcpy(out.data() + i * sizeof(v), &v, sizeof(v));
                }
            }else if(type == DataType::kImage){
                image_owners.clear();
                while(left > 0){
                    uint32_t width = 0;
                    uint32_t height = 0;
                    uint16_t pixel_format = 0;
                    uint16_t flags = 0;
                    uint8_t plane_count = 0;
                    uint8_t reserved = 0;
                    if(!agv::detail::ReadU32(cur, left, width)
                        || !agv::detail::ReadU32(cur, left, height)
                        || !agv::detail::ReadU16(cur, left, pixel_format)
                        || !agv::detail::ReadU16(cur, left, flags)
                        || !agv::detail::ReadU8(cur, left, plane_count)
                        || !agv::detail::ReadU8(cur, left, reserved)){
                        return false;
                    }
                    if(plane_count == 0 || plane_count > 3){
                        return false;
                    }
                    ImageData img{};
                    img.width = width;
                    img.height = height;
                    img.pixel_format = pixel_format;
                    img.flags = flags;
                    img.plane_count = plane_count;
                    for(uint8_t i = 0; i < plane_count; ++i){
                        if(!agv::detail::ReadU32(cur, left, img.planes[i].stride)
                            || !agv::detail::ReadU32(cur, left, img.planes[i].size)){
                            return false;
                        }
                    }
                    const size_t offset = out.size();
                    out.resize(offset + sizeof(ImageData));
                    std::memcpy(out.data() + offset, &img, sizeof(img));
                    image_owners.push_back(nullptr);
                }
            }else if(type == DataType::kBool){
                out.resize(count * sizeof(bool), Byte{0});
                for(size_t i = 0; i < count; ++i){
                    uint8_t b = 0;
                    if(!agv::detail::ReadU8(cur, left, b)){
                        return false;
                    }
                    bool flag = b != 0;
                    std::memcpy(out.data() + i * sizeof(flag), &flag, sizeof(flag));
                }
            }
            return true;
        }
    }

    DataBuffer::DataBuffer(const DataSpec& spec)
        :ds_(spec)
    {
        if(isFixedSize()){
            if(IsFundamentalType(ds_.major_type)){
                fundamental_bytes_.resize(ds_.arry_size * GetFundamentalTypeSize(ds_.major_type), Byte{0});
            }else{
                bytes_table_.resize(ds_.arry_size);
            }        
        }
        value_size_ = getSize();
        if(ds_.major_type == DataType::kImage){
            image_owners_.resize(value_size_);
        }
    }

    DataBuffer::~DataBuffer()
    {
    }

    ByteBuffer DataBuffer::serializeToBytes() const
    {
        std::shared_lock lk(io_mutex_);
        ByteBuffer payload;
        agv::detail::AppendBytes(payload, ds_.serializeToBytes());

        // 基础类型数组按小端逐元素编码；图像仅写入元数据，不写入进程内指针。
        ByteBuffer fundamental_payload;
        AppendFundamentalPayload(ds_.major_type, fundamental_bytes_, fundamental_payload);
        agv::detail::WriteU32(payload, static_cast<uint32_t>(fundamental_payload.size()));
        agv::detail::AppendBytes(payload, fundamental_payload);

        VecVBPProxy vvpp;
        if(!bytes_table_.empty()){
            auto& values = vvpp.mutableData();
            values.resize(bytes_table_.size());
            for(size_t i = 0; i < bytes_table_.size(); ++i){
                values[i].mutableData() = bytes_table_[i];
            }
        }
        agv::detail::AppendBytes(payload, vvpp.serializeToBytes());
        agv::detail::WriteU32(payload, static_cast<uint32_t>(value_size_));

        ByteBuffer framed;
        agv::detail::WriteFramedBytes(framed, agv::detail::kDataBufferMagic, payload);
        return framed;
    }

    size_t DataBuffer::loadBytes(ConsBytePtr buffer, size_t size)
    {
        std::unique_lock lk(io_mutex_);
        ConsBytePtr payload = nullptr;
        size_t payload_size = 0;
        if(!agv::detail::ReadFramedBytes(buffer, size, agv::detail::kDataBufferMagic, payload, payload_size)){
            return 0;
        }
        ConsBytePtr cur = payload;
        size_t left = payload_size;
        auto finish_bytes = ds_.loadBytes(cur, left);
        if(finish_bytes == 0 || finish_bytes > left){
            return 0;
        }
        cur += finish_bytes;
        left -= finish_bytes;

        uint32_t fundamental_size = 0;
        if(!agv::detail::ReadU32(cur, left, fundamental_size) || fundamental_size > left){
            return 0;
        }
        ConsBytePtr fund_cur = cur;
        size_t fund_left = fundamental_size;
        if(!ReadFundamentalPayload(ds_.major_type, fundamental_size, fund_cur, fund_left, fundamental_bytes_, image_owners_)){
            return 0;
        }
        if(fund_left != 0){
            return 0;
        }
        cur += fundamental_size;
        left -= fundamental_size;

        VecVBPProxy vvpp;
        finish_bytes = vvpp.loadBytes(cur, left);
        if(finish_bytes == 0 || finish_bytes > left){
            return 0;
        }
        bytes_table_.resize(vvpp.data().size());
        for(size_t i = 0; i < bytes_table_.size(); ++i){
            bytes_table_[i] = vvpp.data()[i].data();
        }
        cur += finish_bytes;
        left -= finish_bytes;

        uint32_t value_size = 0;
        if(!agv::detail::ReadU32(cur, left, value_size)){
            AGV_LOG_ERROR("Serialized data buffer lacks value size field!");
            return 0;
        }
        if(left != 0){
            return 0;
        }
        // 声明值不得大于实际装载容量，避免后续按此值读写时越界。
        value_size_ = std::min<size_t>(value_size, getSize());
        version_.fetch_add(1, std::memory_order_relaxed);
        return agv::detail::kPortableHeaderSize + payload_size;
    }

    ByteBuffer DataBuffer::serializeImagePixels(ImagePayloadPolicy policy) const
    {
        std::shared_lock lk(io_mutex_);
        ByteBuffer framed;
        if(policy == ImagePayloadPolicy::kMetadataOnly || ds_.major_type != DataType::kImage || fundamental_bytes_.empty()){
            return framed;
        }
        const size_t image_count = sizeof(ImageData) == 0 ? 0 : fundamental_bytes_.size() / sizeof(ImageData);
        if(image_count != 1){
            AGV_LOG_ERROR("serializeImagePixels supports single image only, count:{}", image_count);
            return framed;
        }
        const ImageData* img = reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
        if(img->planes[0].data == nullptr || img->plane_count == 0 || img->plane_count > 3){
            return framed;
        }
        ByteBuffer payload;
        agv::detail::WriteU32(payload, img->width);
        agv::detail::WriteU32(payload, img->height);
        agv::detail::WriteU16(payload, img->pixel_format);
        agv::detail::WriteU16(payload, img->flags);
        agv::detail::WriteU8(payload, img->plane_count);
        agv::detail::WriteU8(payload, 0);
        for(uint8_t i = 0; i < img->plane_count; ++i){
            const ImagePlane plane = img->plane(i);
            agv::detail::WriteU32(payload, plane.stride);
            agv::detail::WriteU32(payload, plane.size);
        }
        for(uint8_t i = 0; i < img->plane_count; ++i){
            const ImagePlane plane = img->plane(i);
            if(plane.data != nullptr && plane.size > 0){
                const auto* begin = static_cast<const Byte*>(plane.data);
                agv::detail::AppendBytes(payload, ByteBuffer(begin, begin + plane.size));
            }
        }
        agv::detail::WriteFramedBytes(framed, kImagePixelsMagic, payload);
        return framed;
    }

    size_t DataBuffer::loadImagePixels(ConsBytePtr buffer, size_t size)
    {
        ConsBytePtr payload = nullptr;
        size_t payload_size = 0;
        if(!agv::detail::ReadFramedBytes(buffer, size, kImagePixelsMagic, payload, payload_size)){
            return 0;
        }
        size_t left = payload_size;
        ConsBytePtr cur = payload;
        uint32_t width = 0;
        uint32_t height = 0;
        uint16_t pixel_format = 0;
        uint16_t flags = 0;
        uint8_t plane_count = 0;
        uint8_t reserved = 0;
        if(!agv::detail::ReadU32(cur, left, width)
            || !agv::detail::ReadU32(cur, left, height)
            || !agv::detail::ReadU16(cur, left, pixel_format)
            || !agv::detail::ReadU16(cur, left, flags)
            || !agv::detail::ReadU8(cur, left, plane_count)
            || !agv::detail::ReadU8(cur, left, reserved)){
            return 0;
        }
        if(plane_count == 0 || plane_count > 3){
            return 0;
        }
        ImagePlane planes[3];
        for(uint8_t i = 0; i < plane_count; ++i){
            if(!agv::detail::ReadU32(cur, left, planes[i].stride)
                || !agv::detail::ReadU32(cur, left, planes[i].size)){
                return 0;
            }
        }
        size_t total = 0;
        for(uint8_t i = 0; i < plane_count; ++i){
            total += planes[i].size;
        }
        if(left != total){
            return 0;
        }
        auto pixels = std::make_shared<ByteBuffer>(total);
        size_t offset = 0;
        for(uint8_t i = 0; i < plane_count; ++i){
            if(planes[i].size > 0){
                std::memcpy(pixels->data() + offset, cur, planes[i].size);
                planes[i].data = pixels->data() + offset;
                offset += planes[i].size;
                cur += planes[i].size;
            }else{
                planes[i].data = nullptr;
            }
        }
        ImageData img{};
        img.width = width;
        img.height = height;
        img.pixel_format = pixel_format;
        img.flags = flags;
        img.plane_count = plane_count;
        for(uint8_t i = 0; i < plane_count; ++i){
            img.planes[i] = planes[i];
        }
        setImageValue(img, pixels, 0);
        return agv::detail::kPortableHeaderSize + payload_size;
    }

    DataSpec DataBuffer::dataSpec() const
    {
        std::shared_lock lk(io_mutex_);
        return ds_;
    }

    Time DataBuffer::lastModifyTime() const
    {
        std::shared_lock lk(io_mutex_);
        return last_modify_time_;
    }

    DataBufferSnapshot DataBuffer::snapshot() const
    {
        return DataBufferSnapshot(*this);
    }

    size_t DataBuffer::valueSize() const
    {
        std::shared_lock lk(io_mutex_);
        return value_size_;
    }

    size_t DataBuffer::getSize() const
    {
        return IsFundamentalType(ds_.major_type) ? fundamental_bytes_.size() : bytes_table_.size();
    }

    bool DataBuffer::resize(size_t number)
    {
        std::unique_lock lk(io_mutex_);
        if(isFixedSize()){
            return false;
        }
        value_size_ = number;
        if(IsFundamentalType(ds_.major_type)){
            fundamental_bytes_.resize(value_size_ * GetFundamentalTypeSize(ds_.major_type), Byte{0});
        }else{
            bytes_table_.resize(value_size_);
        }
        if(ds_.major_type == DataType::kImage){
            image_owners_.resize(value_size_);
        }
        version_.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

    void DataBuffer::erase(size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(isFixedSize()){
            AGV_LOG_ERROR("Fixed data buffer cannot execute erase operation!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        if(ds_.major_type == DataType::kImage && idx < image_owners_.size()){
            image_owners_.erase(image_owners_.begin() + idx);
        }
        if(IsFundamentalType(ds_.major_type)){
            const size_t type_size = GetFundamentalTypeSize(ds_.major_type);
            auto start_iter = fundamental_bytes_.begin() + type_size * idx;
            auto last_iter = start_iter + type_size;
            fundamental_bytes_.erase(start_iter, last_iter);
        }else{
            bytes_table_.erase(bytes_table_.begin() + idx);
        }
        value_size_ = getSize();
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    void DataBuffer::setIntValue(int v, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kInt){
            AGV_LOG_ERROR("Data buffer is not integer type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        int* pvalue = reinterpret_cast<int*>(fundamental_bytes_.data());
        *(pvalue + idx) = v;
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    void DataBuffer::setIntValue(const int* vp, size_t size)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kInt){
            AGV_LOG_ERROR("Data buffer is not integer type!");
            return;
        }
        if(vp == nullptr || size == 0){
            AGV_LOG_ERROR("Invalid param 'vp' or 'size'!");
            return;
        }
        auto safe_size = std::min<size_t>(size, value_size_);
        memcpy(fundamental_bytes_.data(), vp, safe_size * sizeof(int));
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    std::optional<int> DataBuffer::getIntValue(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kInt){
            AGV_LOG_ERROR("Data buffer is not integer type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const int* pvalue = reinterpret_cast<const int*>(fundamental_bytes_.data());
        assert(pvalue);
        return std::optional<int>(*(pvalue + idx));
    }

    int* DataBuffer::getIntPointer()
    {
        if(ds_.major_type != DataType::kInt){
            AGV_LOG_ERROR("Data buffer is not integer type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<int*>(fundamental_bytes_.data());
    }

    const int *DataBuffer::getIntPointer() const
    {
        if(ds_.major_type != DataType::kInt){
            AGV_LOG_ERROR("Data buffer is not integer type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<const int*>(fundamental_bytes_.data());
    }

    void DataBuffer::setFloatValue(float v, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kFloat){
            AGV_LOG_ERROR("Data buffer is not float type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        float* pvalue = reinterpret_cast<float*>(fundamental_bytes_.data());
        *(pvalue + idx) = v;
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    void DataBuffer::setFloatValue(const float* vp, size_t size)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kFloat){
            AGV_LOG_ERROR("Data buffer is not float type!");
            return;
        }
        if(vp == nullptr || size == 0){
            AGV_LOG_ERROR("Invalid param 'vp' or 'size'!");
            return;
        }
        auto safe_size = std::min<size_t>(size, value_size_);
        memcpy(fundamental_bytes_.data(), vp, safe_size * sizeof(float));
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    std::optional<float> DataBuffer::getFloatValue(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kFloat){
            AGV_LOG_ERROR("Data buffer is not float type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const float* pvalue = reinterpret_cast<const float*>(fundamental_bytes_.data());
        assert(pvalue);
        return std::optional<float>(*(pvalue + idx));
    }

    float* DataBuffer::getFloatPointer()
    {
        if(ds_.major_type != DataType::kFloat){
            AGV_LOG_ERROR("Data buffer is not float type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<float*>(fundamental_bytes_.data());
    }

    const float *DataBuffer::getFloatPointer() const
    {
        if(ds_.major_type != DataType::kFloat){
            AGV_LOG_ERROR("Data buffer is not float type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<const float*>(fundamental_bytes_.data());
    }

    void DataBuffer::setBoolValue(bool v, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kBool){
            AGV_LOG_ERROR("Data buffer is not bool type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        bool* pvalue = reinterpret_cast<bool*>(fundamental_bytes_.data());
        *(pvalue + idx) = v;
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    std::optional<bool> DataBuffer::getBoolValue(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kBool){
            AGV_LOG_ERROR("Data buffer is not bool type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const bool* pvalue = reinterpret_cast<const bool*>(fundamental_bytes_.data());
        return std::optional<bool>(*(pvalue + idx));
    }

    bool* DataBuffer::getBoolPointer()
    {
        if(ds_.major_type != DataType::kBool){
            AGV_LOG_ERROR("Data buffer is not bool type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<bool*>(fundamental_bytes_.data());
    }

    const bool* DataBuffer::getBoolPointer() const
    {
        if(ds_.major_type != DataType::kBool){
            AGV_LOG_ERROR("Data buffer is not bool type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<const bool*>(fundamental_bytes_.data());
    }

    void DataBuffer::setImageValue(const ImageData& v, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        ImageData* pvalue = reinterpret_cast<ImageData*>(fundamental_bytes_.data());
        *(pvalue + idx) = v;
        if(idx < image_owners_.size()){
            image_owners_[idx].reset();
        }
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    void DataBuffer::setImageValue(const ImageHandle& v, size_t idx)
    {
        setImageValue(v.image(), v.owner(), idx);
    }

    void DataBuffer::setImageValue(const ImageData& v, std::shared_ptr<void> owner, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        if(idx < image_owners_.size()){
            image_owners_[idx] = std::move(owner);
        }
        ImageData* pvalue = reinterpret_cast<ImageData*>(fundamental_bytes_.data());
        *(pvalue + idx) = v;
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    std::optional<ImageHandle> DataBuffer::getImageHandle(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const ImageData* pvalue = reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
        std::shared_ptr<void> owner = idx < image_owners_.size() ? image_owners_[idx] : nullptr;
        return ImageHandle(*(pvalue + idx), std::move(owner));
    }

    std::optional<ImageData> DataBuffer::getImageValue(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const ImageData* pvalue = reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
        assert(pvalue);
        return std::optional<ImageData>(*(pvalue + idx));
    }

    ImageData* DataBuffer::getImagePointer()
    {
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<ImageData*>(fundamental_bytes_.data());
    }

    const ImageData* DataBuffer::getImagePointer() const
    {
        if(ds_.major_type != DataType::kImage){
            AGV_LOG_ERROR("Data buffer is not image type!");
            return nullptr;
        }
        if(fundamental_bytes_.empty()){
            return nullptr;
        }
        return reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
    }

    void DataBuffer::setStringValue(const char* source, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kString){
            AGV_LOG_ERROR("Data buffer is not 'string' type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        if(source == nullptr){
            bytes_table_[idx].clear();
            version_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        auto& dst_bytes = bytes_table_[idx];
        dst_bytes.resize(strlen(source) + 1);
        memcpy(dst_bytes.data(), source, strlen(source));
        dst_bytes[strlen(source)] = Byte{0};
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    void DataBuffer::setStringValue(const MultiStrings& strs)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kString){
            AGV_LOG_ERROR("Data buffer is not 'string' type!");
            return;
        }
        if(strs.empty()){
            bytes_table_.clear();
            version_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        const auto safe_size = std::min<size_t>(strs.size(), value_size_);
        if(bytes_table_.size() < safe_size){
            bytes_table_.resize(safe_size);
        }
        std::transform(strs.begin(), strs.begin() + safe_size, bytes_table_.begin(), [](const auto& s){
            ByteBuffer bytes(s.size() + 1, Byte{0});
            memcpy(bytes.data(), s.c_str(), s.size());
            bytes[s.size()] = Byte{0};
            return bytes;
        });
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    const char* DataBuffer::getStringValue(size_t idx) const
    {
        if(ds_.major_type != DataType::kString){
            AGV_LOG_ERROR("Data buffer is not 'string' type!");
            return nullptr;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return nullptr;
        }
        return (const char*)bytes_table_[idx].data();
    }

    std::optional<std::string> DataBuffer::getStringValueCopy(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kString){
            AGV_LOG_ERROR("Data buffer is not 'string' type!");
            return std::nullopt;
        }
        if(idx >= value_size_ || idx >= bytes_table_.size()){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        const auto& bytes = bytes_table_[idx];
        if(bytes.empty()){
            // 与 DataBufferSnapshot 一致：从未写入的槽位没有可复制值。
            return std::nullopt;
        }
        const auto terminator = std::find(bytes.begin(), bytes.end(), Byte{0});
        return std::string(reinterpret_cast<const char*>(bytes.data()), static_cast<size_t>(terminator - bytes.begin()));
    }

    MultiStrings DataBuffer::getAllStringValues() const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kString){
            AGV_LOG_ERROR("Data buffer is not 'string' type!");
            return {};
        }
        MultiStrings strs;
        std::for_each(bytes_table_.begin(), bytes_table_.end(), [&strs](const auto& it){
            // 未写入的槽位缓冲为空，直接构造 std::string 会读取空指针。
            strs.push_back(it.empty() ? std::string() : std::string((const char*)it.data()));
        });
        return strs;
    }

    void DataBuffer::setBytesValue(const Byte* source, size_t byte_size, size_t idx)
    {
        std::unique_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kBytes){
            AGV_LOG_ERROR("Data buffer is not 'bytes' type!");
            return;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return;
        }
        if(source == nullptr || byte_size == 0){
            bytes_table_[idx].clear();
            version_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        auto& dst_bytes = bytes_table_[idx];
        dst_bytes.resize(byte_size);
        memcpy(dst_bytes.data(), source, byte_size);
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    std::optional<ByteBuffer> DataBuffer::getBytesValue(size_t idx) const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kBytes){
            AGV_LOG_ERROR("Data buffer is not 'bytes' type!");
            return std::nullopt;
        }
        if(idx >= value_size_){
            AGV_LOG_ERROR("Index:{} out of range! size:{}", idx, value_size_);
            return std::nullopt;
        }
        return std::optional<ByteBuffer>(bytes_table_[idx]);
    }

    const MultiByteBuffers& DataBuffer::getAllBytesValues() const
    {
        return bytes_table_;
    }

    MultiByteBuffers DataBuffer::getAllBytesValuesCopy() const
    {
        std::shared_lock lk(io_mutex_);
        if(ds_.major_type != DataType::kBytes){
            AGV_LOG_ERROR("Data buffer is not 'bytes' type!");
            return {};
        }
        return bytes_table_;
    }

    void DataBuffer::updateModifyTime(Time t)
    {
        std::unique_lock lk(io_mutex_);
        last_modify_time_ = t;
        version_.fetch_add(1, std::memory_order_relaxed);
    }

    namespace
    {
        ByteBuffer::const_iterator FindTerminator(const ByteBuffer& bytes)
        {
            return std::find(bytes.begin(), bytes.end(), static_cast<Byte>(0));
        }
    }

    DataBufferSnapshot::DataBufferSnapshot(const DataBuffer& src)
    {
        std::shared_lock lk(src.io_mutex_);
        ds_ = src.ds_;
        fundamental_bytes_ = src.fundamental_bytes_;
        bytes_table_ = src.bytes_table_;
        image_owners_ = src.image_owners_;
        value_size_ = src.value_size_;
        version_ = src.version_.load(std::memory_order_relaxed);
    }

    std::optional<int> DataBufferSnapshot::getIntValue(size_t idx) const
    {
        const size_t element_size = sizeof(int);
        const size_t required_bytes = (idx + 1) * element_size;
        if(ds_.major_type != DataType::kInt || idx >= value_size_ || required_bytes > fundamental_bytes_.size()){
            return std::nullopt;
        }
        const auto* pvalue = reinterpret_cast<const int*>(fundamental_bytes_.data());
        return std::optional<int>(*(pvalue + idx));
    }

    std::optional<float> DataBufferSnapshot::getFloatValue(size_t idx) const
    {
        const size_t element_size = sizeof(float);
        const size_t required_bytes = (idx + 1) * element_size;
        if(ds_.major_type != DataType::kFloat || idx >= value_size_ || required_bytes > fundamental_bytes_.size()){
            return std::nullopt;
        }
        const auto* pvalue = reinterpret_cast<const float*>(fundamental_bytes_.data());
        return std::optional<float>(*(pvalue + idx));
    }

    std::optional<bool> DataBufferSnapshot::getBoolValue(size_t idx) const
    {
        const size_t element_size = sizeof(bool);
        const size_t required_bytes = (idx + 1) * element_size;
        if(ds_.major_type != DataType::kBool || idx >= value_size_ || required_bytes > fundamental_bytes_.size()){
            return std::nullopt;
        }
        const auto* pvalue = reinterpret_cast<const bool*>(fundamental_bytes_.data());
        return std::optional<bool>(*(pvalue + idx));
    }

    std::optional<ImageHandle> DataBufferSnapshot::getImageHandle(size_t idx) const
    {
        const size_t element_size = sizeof(ImageData);
        const size_t required_bytes = (idx + 1) * element_size;
        if(ds_.major_type != DataType::kImage || idx >= value_size_ || required_bytes > fundamental_bytes_.size()){
            return std::nullopt;
        }
        const auto* pvalue = reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
        std::shared_ptr<void> owner = idx < image_owners_.size() ? image_owners_[idx] : nullptr;
        return ImageHandle(*(pvalue + idx), std::move(owner));
    }

    std::optional<ImageData> DataBufferSnapshot::getImageValue(size_t idx) const
    {
        const size_t element_size = sizeof(ImageData);
        const size_t required_bytes = (idx + 1) * element_size;
        if(ds_.major_type != DataType::kImage || idx >= value_size_ || required_bytes > fundamental_bytes_.size()){
            return std::nullopt;
        }
        const auto* pvalue = reinterpret_cast<const ImageData*>(fundamental_bytes_.data());
        return std::optional<ImageData>(*(pvalue + idx));
    }

    std::optional<std::string> DataBufferSnapshot::getStringValue(size_t idx) const
    {
        if(ds_.major_type != DataType::kString || idx >= value_size_ || idx >= bytes_table_.size()){
            return std::nullopt;
        }
        const auto& bytes = bytes_table_[idx];
        if(bytes.empty()){
            // 未写入的值没有可复制的字节，返回空值而不是构造空指针字符串。
            return std::nullopt;
        }
        const auto terminator = FindTerminator(bytes);
        return std::string(reinterpret_cast<const char*>(bytes.data()), static_cast<size_t>(terminator - bytes.begin()));
    }

    std::optional<ByteBuffer> DataBufferSnapshot::getBytesValue(size_t idx) const
    {
        if(ds_.major_type != DataType::kBytes || idx >= value_size_ || idx >= bytes_table_.size()){
            return std::nullopt;
        }
        return std::optional<ByteBuffer>(bytes_table_[idx]);
    }

}
