/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool.h  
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
#ifndef __agile_vision_core_topology_codec_h__
#define __agile_vision_core_topology_codec_h__

#include <vector>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/serialization_frame.h"

namespace agv::core {

    class Solution;
    class Procedure;
    class Process;
    class Tool;
    class ToolFactory;
    struct PinBinding;
    struct DataSpec;
    class InputPin;
    class OutputPin;
    class ToolProperty;

    /// @brief 拓扑帧编解码器：把方案结构写成字节流、或从字节流重建。
    /// 领域对象只描述“结构 + 元数据 + 属性值”；魔数、版本、段、上限与兼容分支集中在这里。
    /// 引脚数据（OutputPin 的 DataBuffer）永远不进入编码器：它是管道里的瞬时值。
    class AGV_CORE_API TopologyCodec
    {
    public:
        static ByteBuffer Write(const Solution& solution);
        static ByteBuffer Write(const Procedure& procedure);
        static ByteBuffer Write(const Process& process);
        static ByteBuffer Write(const Tool& tool);

        /** @brief 从拓扑帧重建；factory 为空时只能复用对象里已存在的同 iid 工具。
         *  返回消费的字节数，失败返回 0（失败时对象内容保持调用前状态与否不做承诺）。 */
        static size_t Read(ConsBytePtr buffer, size_t size, Solution& out, ToolFactory* factory = nullptr);
        static size_t Read(ConsBytePtr buffer, size_t size, Procedure& out, ToolFactory* factory = nullptr);
        static size_t Read(ConsBytePtr buffer, size_t size, Process& out, ToolFactory* factory = nullptr);
        static size_t Read(ConsBytePtr buffer, size_t size, Tool& out, ToolFactory* factory = nullptr);

    private:
        static ByteBuffer WriteSolution(const Solution& solution);
        static ByteBuffer WriteProcedure(const Procedure& procedure, detail::TopologyContext& ctx);
        static ByteBuffer WriteProcess(const Process& process, detail::TopologyContext& ctx);
        static ByteBuffer WriteTool(const Tool& tool, detail::TopologyContext& ctx);

        static size_t ReadSolution(ConsBytePtr buffer, size_t size, Solution& out, ToolFactory* factory);
        static size_t ReadProcedure(ConsBytePtr buffer, size_t size, Procedure& out, ToolFactory* factory);
        static size_t ReadProcess(ConsBytePtr buffer, size_t size, Process& out, ToolFactory* factory, detail::TopologyContext& ctx);
        static size_t ReadTool(
            ConsBytePtr buffer,
            size_t size,
            Tool& out,
            ToolFactory* factory,
            detail::TopologyContext& ctx,
            std::vector<PinBinding>* bindings);
        /// @brief 按方向创建/复用引脚；同一 key 已存在于另一方向时返回 false。
        static bool EnsurePin(
            Tool& tool,
            const PinKey& key,
            PinDirection direction,
            const DataSpec& spec,
            InputPin** out_input,
            OutputPin** out_output);
        /// @brief 按 key 创建/复用属性；已声明但规格不一致时返回 nullptr。
        static ToolProperty* EnsureProperty(Tool& tool, const PinKey& key, const DataSpec& spec, const String& alias);
    };

}

#endif
