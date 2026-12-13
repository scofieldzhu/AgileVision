/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: serialization_frame.h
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

#ifndef __agile_vision_core_serialization_frame_h__
#define __agile_vision_core_serialization_frame_h__

#include <cstdint>
#include <string>
#include "agile_vision/basic/basic_typedef.h"

namespace agv::core::detail {

    // 各层帧类型标识，ASCII 小端排列：AGVS/AGVP/AGVT（方案/过程/工具）。
    constexpr uint32_t kSolutionFrameMagic = 0x53475641;
    constexpr uint32_t kProcessFrameMagic = 0x50564741;
    constexpr uint32_t kToolFrameMagic = 0x54564741;
    // 工具帧尾部的可选子过程段标记（ASCII 小端 "PCGM"），旧帧无此段仍可解析。
    constexpr uint32_t kChildProcessSegmentMagic = 0x4D474350;
    // 工具帧尾部的可选属性段标记（ASCII 小端 "PRPS"）：v2 起属性不再占用引脚记录。
    constexpr uint32_t kPropertySegmentMagic = 0x53505250;
    // 拓扑帧版本：v1 属性写在引脚记录里；v2 属性独立成段但仍保留引脚载荷槽；
    // v3 起引脚记录只含元数据；v4 链接记录去掉 data_location；v5 子过程段从工具帧移到进程帧；
    // v6 去掉子过程段里从未被消费的 active_iid 字段；v7 删除 Procedure 层，方案帧直接编码根过程列表。
    // 方案帧只接受当前版本（旧方案文件不再兼容）；工具/过程帧仍保留历史记录的读取能力。
    constexpr uint32_t kTopologyMinVersion = 1;
    constexpr uint32_t kTopologyVersion = 7;
    // 引脚记录类型（帧内判别值，与 PinDirection 解耦）：2 仅用于读取 v1 旧帧里的属性记录。
    constexpr uint8_t kPinRecordInput = 0;
    constexpr uint8_t kPinRecordOutput = 1;
    constexpr uint8_t kPinRecordLegacyProperty = 2;
    constexpr int kMaxTreeDepth = 16;
    constexpr int kMaxTreeNodes = 256;

    /// @brief 递归加载上下文：限制子过程树深度与节点总数，防止畸形帧导致栈溢出或超大分配。
    struct TopologyContext
    {
        int depth = 0;
        int node_count = 0;
    };
    constexpr size_t kMaxFrameBytes = 256u * 1024u * 1024u;
    constexpr size_t kMaxFieldBytes = 64u * 1024u * 1024u;

    // 以下编码统一使用小端，避免宿主端序影响方案文件。
    inline void WriteU32(ByteBuffer& out, uint32_t v)
    {
        out.push_back(static_cast<Byte>(v & 0xFFu));
        out.push_back(static_cast<Byte>((v >> 8) & 0xFFu));
        out.push_back(static_cast<Byte>((v >> 16) & 0xFFu));
        out.push_back(static_cast<Byte>((v >> 24) & 0xFFu));
    }

    inline bool ReadU32(ConsBytePtr& cur, size_t& left, uint32_t& v)
    {
        if(left < 4){
            return false;
        }
        const auto* p = reinterpret_cast<const unsigned char*>(cur);
        v = static_cast<uint32_t>(p[0]) |
            (static_cast<uint32_t>(p[1]) << 8) |
            (static_cast<uint32_t>(p[2]) << 16) |
            (static_cast<uint32_t>(p[3]) << 24);
        cur += 4;
        left -= 4;
        return true;
    }

    inline void WriteU8(ByteBuffer& out, uint8_t v)
    {
        out.push_back(static_cast<Byte>(v));
    }

    inline bool ReadU8(ConsBytePtr& cur, size_t& left, uint8_t& v)
    {
        if(left < 1){
            return false;
        }
        v = static_cast<uint8_t>(*cur);
        ++cur;
        --left;
        return true;
    }

    inline void WriteBytes(ByteBuffer& out, const void* data, size_t size)
    {
        WriteU32(out, static_cast<uint32_t>(size));
        const auto* p = static_cast<const unsigned char*>(data);
        for(size_t i = 0; i < size; ++i){
            out.push_back(static_cast<Byte>(p[i]));
        }
    }

    inline bool ReadBytes(ConsBytePtr& cur, size_t& left, ConsBytePtr& data, size_t& size)
    {
        uint32_t len = 0;
        if(!ReadU32(cur, left, len) || len > kMaxFieldBytes || len > left){
            return false;
        }
        data = cur;
        size = len;
        cur += len;
        left -= len;
        return true;
    }

    inline void WriteString(ByteBuffer& out, const std::string& s)
    {
        WriteBytes(out, s.data(), s.size());
    }

    inline bool ReadString(ConsBytePtr& cur, size_t& left, std::string& s)
    {
        ConsBytePtr data = nullptr;
        size_t len = 0;
        if(!ReadBytes(cur, left, data, len)){
            return false;
        }
        const auto* chars = reinterpret_cast<const char*>(data);
        s.assign(chars, len);
        return true;
    }

    inline void WriteFrameHeader(ByteBuffer& out, uint32_t magic, uint32_t payload_size)
    {
        WriteU32(out, magic);
        WriteU32(out, kTopologyVersion);
        WriteU32(out, payload_size);
    }

    inline bool ReadFrameHeader(ConsBytePtr& cur, size_t& left, uint32_t expected_magic, uint32_t& payload_size, uint32_t* out_version = nullptr)
    {
        uint32_t magic = 0;
        uint32_t version = 0;
        if(!ReadU32(cur, left, magic) || !ReadU32(cur, left, version) || !ReadU32(cur, left, payload_size)){
            return false;
        }
        if(magic != expected_magic || version < kTopologyMinVersion || version > kTopologyVersion){
            return false;
        }
        if(out_version != nullptr){
            *out_version = version;
        }
        return payload_size <= left && payload_size <= kMaxFrameBytes;
    }

}

#endif
