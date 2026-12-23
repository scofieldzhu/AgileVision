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
#include "agile_vision/basic/portable_stream.h"

namespace agv::core::detail {

    // 帧类型标识，ASCII 小端排列：AGVP/AGVT（过程/工具）。
    constexpr uint32_t kProcessFrameMagic = 0x50564741;
    constexpr uint32_t kToolFrameMagic = 0x54564741;
    // 工具帧尾部的可选子过程段标记（ASCII 小端 "PCGM"），旧帧无此段仍可解析。
    constexpr uint32_t kChildProcessSegmentMagic = 0x4D474350;
    // 工具帧尾部的可选属性段标记（ASCII 小端 "PRPS"）：v2 起属性不再占用引脚记录。
    constexpr uint32_t kPropertySegmentMagic = 0x53505250;
    // 拓扑帧版本：v1 属性写在引脚记录里；v2 属性独立成段但仍保留引脚载荷槽；
    // v3 起引脚记录只含元数据；v4 链接记录去掉 data_location；v5 子过程段从工具帧移到进程帧；
    // v6 去掉子过程段里从未被消费的 active_iid 字段；v7 删除 Procedure 层，方案帧直接编码根过程列表。
    // v8 引脚记录移除 deprecated 字节；v9 DataSpec 移除 subtype（2×uint32）并重命名 data_type。
    // 方案帧只接受当前版本（旧方案文件不再兼容）；工具/过程帧仍保留历史引脚记录格式的读取能力。
    constexpr uint32_t kTopologyMinVersion = 1;
    constexpr uint32_t kTopologyVersion = 9;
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
    // 帧内计数字段的硬上限：先校验计数再分配，避免畸形帧触发超大 reserve/循环。
    constexpr uint32_t kMaxToolsPerProcess = 4096;
    constexpr uint32_t kMaxPinsPerTool = 256;
    constexpr uint32_t kMaxLinksPerTool = 4096;

    // 基础端序读写统一复用 basic/portable_stream.h 的实现，避免两套边界检查漂移。
    using agv::detail::ReadU32;
    using agv::detail::ReadU8;
    using agv::detail::WriteU32;
    using agv::detail::WriteU8;

    inline void WriteBytes(ByteBuffer& out, const void* data, size_t size)
    {
        WriteU32(out, static_cast<uint32_t>(size));
        agv::detail::AppendBytes(out, data, size);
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
        agv::detail::WriteFrameHeader(out, magic, kTopologyVersion, payload_size);
    }

    inline bool ReadFrameHeader(ConsBytePtr& cur, size_t& left, uint32_t expected_magic, uint32_t& payload_size, uint32_t* out_version = nullptr)
    {
        return agv::detail::ReadFrameHeader(cur, left, expected_magic, kTopologyMinVersion, kTopologyVersion, payload_size, out_version, kMaxFrameBytes);
    }

}

#endif
