/*
 *   AgileVision is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: portable_stream.h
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

#ifndef __agile_vision_basic_portable_stream_h__
#define __agile_vision_basic_portable_stream_h__

#include <bit>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include "agile_vision/basic/basic_typedef.h"

namespace agv::detail {

    // 所有 Proxy 字节流统一使用小端编码，避免宿主端序影响持久化文件。
    constexpr uint32_t kPortableStreamVersion = 1;
    constexpr size_t kPortableHeaderSize = 12;

    // 帧魔数按 ASCII 小端排列，便于直接查看字节流前缀。
    constexpr uint32_t kStringMagic = 0x50525453;          // "STRP"
    constexpr uint32_t kArrayXMagic = 0x58525241;          // "ARRX"
    constexpr uint32_t kElementProxyMagic = 0x504D4C45;    // "ELMP"
    constexpr uint32_t kVecProxyMagic = 0x50434556;        // "VECP"
    constexpr uint32_t kDictProxyMagic = 0x50544344;       // "DCTP"
    constexpr uint32_t kRectMagic = 0x54434552;            // "RECT"
    constexpr uint32_t kDataBufferMagic = 0x42544144;      // "DATB"
    constexpr uint32_t kGlobalVariableMagic = 0x56424C47;  // "GLBV"
    constexpr uint32_t kColorMagic = 0x524C4F43;           // "COLR"
    constexpr uint32_t kTextMagic = 0x54584554;            // "TEXT"
    constexpr uint32_t kRoiMagic = 0x4D494F52;             // "ROIM"

    inline void WriteU8(ByteBuffer& out, uint8_t v)
    {
        out.push_back(static_cast<Byte>(v));
    }

    inline bool ReadU8(ConsBytePtr& cur, size_t& left, uint8_t& v)
    {
        if(left < 1){
            return false;
        }
        v = static_cast<uint8_t>(static_cast<unsigned char>(*cur));
        ++cur;
        --left;
        return true;
    }

    inline void WriteU16(ByteBuffer& out, uint16_t v)
    {
        for(size_t i = 0; i < 2; ++i){
            out.push_back(static_cast<Byte>((v >> (8 * i)) & 0xFFu));
        }
    }

    inline bool ReadU16(ConsBytePtr& cur, size_t& left, uint16_t& v)
    {
        if(left < 2){
            return false;
        }
        uint16_t raw = 0;
        for(size_t i = 0; i < 2; ++i){
            const auto byte = static_cast<uint16_t>(static_cast<unsigned char>(cur[i]));
            raw |= static_cast<uint16_t>(byte << (8 * i));
        }
        v = raw;
        cur += 2;
        left -= 2;
        return true;
    }

    inline void WriteU32(ByteBuffer& out, uint32_t v)
    {
        for(size_t i = 0; i < 4; ++i){
            out.push_back(static_cast<Byte>((v >> (8 * i)) & 0xFFu));
        }
    }

    inline bool ReadU32(ConsBytePtr& cur, size_t& left, uint32_t& v)
    {
        if(left < 4){
            return false;
        }
        uint32_t raw = 0;
        for(size_t i = 0; i < 4; ++i){
            const auto byte = static_cast<uint32_t>(static_cast<unsigned char>(cur[i]));
            raw |= byte << (8 * i);
        }
        v = raw;
        cur += 4;
        left -= 4;
        return true;
    }

    inline void WriteU64(ByteBuffer& out, uint64_t v)
    {
        for(size_t i = 0; i < 8; ++i){
            out.push_back(static_cast<Byte>((v >> (8 * i)) & 0xFFu));
        }
    }

    inline bool ReadU64(ConsBytePtr& cur, size_t& left, uint64_t& v)
    {
        if(left < 8){
            return false;
        }
        uint64_t raw = 0;
        for(size_t i = 0; i < 8; ++i){
            const auto byte = static_cast<uint64_t>(static_cast<unsigned char>(cur[i]));
            raw |= byte << (8 * i);
        }
        v = raw;
        cur += 8;
        left -= 8;
        return true;
    }

    // 标量统一按固定字节数小端写出；浮点通过 bit_cast 保持位模式一致。
    template <typename T>
    void WriteScalar(ByteBuffer& out, T v)
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
        static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8, "Unsupported scalar size");
        if constexpr(std::is_same_v<T, bool>){
            WriteU8(out, v ? 1u : 0u);
        }else if constexpr(std::is_integral_v<T>){
            if constexpr(sizeof(T) == 1){
                WriteU8(out, static_cast<uint8_t>(v));
            }else if constexpr(sizeof(T) == 2){
                WriteU16(out, static_cast<uint16_t>(v));
            }else if constexpr(sizeof(T) == 4){
                WriteU32(out, static_cast<uint32_t>(v));
            }else{
                WriteU64(out, static_cast<uint64_t>(v));
            }
        }else{
            static_assert(sizeof(T) == 4 || sizeof(T) == 8, "Unsupported floating point size");
            if constexpr(sizeof(T) == 4){
                WriteU32(out, std::bit_cast<uint32_t>(v));
            }else{
                WriteU64(out, std::bit_cast<uint64_t>(v));
            }
        }
    }

    template <typename T>
    bool ReadScalar(ConsBytePtr& cur, size_t& left, T& v)
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
        static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8, "Unsupported scalar size");
        if(left < sizeof(T)){
            return false;
        }
        if constexpr(std::is_same_v<T, bool>){
            v = static_cast<unsigned char>(*cur) != 0u;
            ++cur;
            --left;
            return true;
        }else{
            if constexpr(std::is_integral_v<T>){
                using U = std::make_unsigned_t<T>;
                U raw = 0;
                for(size_t i = 0; i < sizeof(T); ++i){
                    const auto byte = static_cast<U>(static_cast<unsigned char>(cur[i]));
                    raw |= static_cast<U>(byte << (8 * i));
                }
                v = static_cast<T>(raw);
            }else{
                static_assert(sizeof(T) == 4 || sizeof(T) == 8, "Unsupported floating point size");
                if constexpr(sizeof(T) == 4){
                    uint32_t raw = 0;
                    for(size_t i = 0; i < 4; ++i){
                        const auto byte = static_cast<uint32_t>(static_cast<unsigned char>(cur[i]));
                        raw |= byte << (8 * i);
                    }
                    v = std::bit_cast<T>(raw);
                }else{
                    uint64_t raw = 0;
                    for(size_t i = 0; i < 8; ++i){
                        const auto byte = static_cast<uint64_t>(static_cast<unsigned char>(cur[i]));
                        raw |= byte << (8 * i);
                    }
                    v = std::bit_cast<T>(raw);
                }
            }
            cur += sizeof(T);
            left -= sizeof(T);
            return true;
        }
    }

    // std::byte 不属算术类型，作为单字节标量单独支持。
    inline void WriteScalar(ByteBuffer& out, Byte v)
    {
        out.push_back(v);
    }

    inline bool ReadScalar(ConsBytePtr& cur, size_t& left, Byte& v)
    {
        if(left < 1){
            return false;
        }
        v = *cur;
        ++cur;
        --left;
        return true;
    }

    inline void AppendBytes(ByteBuffer& out, const ByteBuffer& in)
    {
        out.insert(out.end(), in.begin(), in.end());
    }

    // 接受任意对象指针，便于追加 char/std::byte 等来源的原始数据而不丢失字节值。
    // 一次性扩容后整段拷贝，避免逐字节 push_back 反复重分配。
    inline void AppendBytes(ByteBuffer& out, const void* data, size_t size)
    {
        if(size == 0){
            return;
        }
        const auto* bytes = static_cast<const Byte*>(data);
        out.insert(out.end(), bytes, bytes + size);
    }

    // 连续算术数组的批量小端读写：小端宿主的非 bool 数组走单次整段复制；
    // 大端宿主与 bool 数组保持逐元素转换，语义与逐字段 WriteScalar/ReadScalar 一致。
    template <typename T>
    void WriteScalarArray(ByteBuffer& out, const T* values, size_t count)
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8, "Unsupported scalar size");
        if(count == 0){
            return;
        }
        if constexpr(std::is_same_v<T, bool>){
            const size_t offset = out.size();
            out.resize(offset + count);
            for(size_t i = 0; i < count; ++i){
                out[offset + i] = static_cast<Byte>(values[i] ? 1 : 0);
            }
        }else if constexpr(std::endian::native == std::endian::little){
            AppendBytes(out, values, count * sizeof(T));
        }else{
            out.reserve(out.size() + count * sizeof(T));
            for(size_t i = 0; i < count; ++i){
                WriteScalar(out, values[i]);
            }
        }
    }

    // 失败时保持 cur/left 不变；成功时精确消耗 count*sizeof(T) 字节。
    template <typename T>
    bool ReadScalarArray(ConsBytePtr& cur, size_t& left, T* values, size_t count)
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8, "Unsupported scalar size");
        const size_t bytes = count * sizeof(T);
        if(count != 0 && (cur == nullptr || left < bytes)){
            return false;
        }
        if(count == 0){
            return true;
        }
        if constexpr(std::is_same_v<T, bool>){
            for(size_t i = 0; i < count; ++i){
                values[i] = static_cast<unsigned char>(cur[i]) != 0u;
            }
            cur += count;
            left -= count;
        }else if constexpr(std::endian::native == std::endian::little){
            std::memcpy(values, cur, bytes);
            cur += bytes;
            left -= bytes;
        }else{
            for(size_t i = 0; i < count; ++i){
                if(!ReadScalar(cur, left, values[i])){
                    return false;
                }
            }
        }
        return true;
    }

    // 统一帧头：[magic:u32][version:u32][payload_size:u32]，字段均为小端。
    // 通用帧头读写：调用方给出允许的版本区间与载荷上限；portable 自身与 core 拓扑帧共用这一份实现。
    inline void WriteFrameHeader(ByteBuffer& out, uint32_t magic, uint32_t version, uint32_t payload_size)
    {
        WriteU32(out, magic);
        WriteU32(out, version);
        WriteU32(out, payload_size);
    }

    inline bool ReadFrameHeader(ConsBytePtr& cur, size_t& left, uint32_t expected_magic, uint32_t min_version, uint32_t max_version,
        uint32_t& payload_size, uint32_t* out_version = nullptr, size_t max_payload_bytes = 0)
    {
        if(cur == nullptr || left < kPortableHeaderSize){
            return false;
        }
        uint32_t magic = 0;
        uint32_t version = 0;
        if(!ReadU32(cur, left, magic) || !ReadU32(cur, left, version) || !ReadU32(cur, left, payload_size)){
            return false;
        }
        if(magic != expected_magic || version < min_version || version > max_version){
            return false;
        }
        if(payload_size > left || (max_payload_bytes != 0 && payload_size > max_payload_bytes)){
            return false;
        }
        if(out_version != nullptr){
            *out_version = version;
        }
        return true;
    }

    inline void WriteFramedBytes(ByteBuffer& out, uint32_t magic, const ByteBuffer& payload)
    {
        WriteFrameHeader(out, magic, kPortableStreamVersion, static_cast<uint32_t>(payload.size()));
        AppendBytes(out, payload);
    }

    inline bool ReadFramedBytes(ConsBytePtr buffer, size_t size, uint32_t magic, ConsBytePtr& payload, size_t& payload_size)
    {
        if(buffer == nullptr || size < kPortableHeaderSize){
            return false;
        }
        ConsBytePtr cur = buffer;
        size_t left = size;
        uint32_t length = 0;
        if(!ReadFrameHeader(cur, left, magic, kPortableStreamVersion, kPortableStreamVersion, length)){
            return false;
        }
        payload = cur;
        payload_size = length;
        return true;
    }

    // 单缓冲写入器：直接追加到目标 ByteBuffer；帧头先写占位长度，写完 payload 再回填。
    class ByteWriter
    {
    public:
        explicit ByteWriter(ByteBuffer& out)
            :out_(out)
        {}

        size_t size()const{ return out_.size(); }
        ByteBuffer& buffer(){ return out_; }

        size_t beginFrame(uint32_t magic)
        {
            const size_t start = out_.size();
            WriteFrameHeader(out_, magic, kPortableStreamVersion, 0);
            return start;
        }

        void endFrame(size_t start)
        {
            const auto payload_size = static_cast<uint32_t>(out_.size() - start - kPortableHeaderSize);
            for(size_t i = 0; i < 4; ++i){
                out_[start + 8 + i] = static_cast<Byte>((payload_size >> (8 * i)) & 0xFFu);
            }
        }

    private:
        ByteBuffer& out_;
    };

    // 字符串帧（STRP）的统一读写：Text / VecProxy / DictProxy / GlobalVariable 共用这一份实现。
    // 嵌套容器（VecProxy/DictProxy/Text）直接调用这两个函数，不必为每个元素构造临时代理对象。
    inline void WriteString(ByteBuffer& out, std::string_view text)
    {
        ByteWriter writer(out);
        const auto start = writer.beginFrame(kStringMagic);
        WriteU32(out, static_cast<uint32_t>(text.size()));
        AppendBytes(out, text.data(), text.size());
        writer.endFrame(start);
    }

    // 返回消费的字节数，失败返回 0 且不修改 text；帧内多一字节或少一字节都判为损坏。
    inline size_t ReadString(ConsBytePtr buffer, size_t size, std::string& text)
    {
        ConsBytePtr payload = nullptr;
        size_t payload_size = 0;
        if(!ReadFramedBytes(buffer, size, kStringMagic, payload, payload_size)){
            return 0;
        }
        ConsBytePtr cur = payload;
        size_t left = payload_size;
        uint32_t text_size = 0;
        if(!ReadU32(cur, left, text_size) || text_size != left){
            return 0;
        }
        text.assign(reinterpret_cast<const char*>(cur), static_cast<size_t>(text_size));
        return kPortableHeaderSize + payload_size;
    }

}

#endif
