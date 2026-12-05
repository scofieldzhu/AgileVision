/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_document.h  
 *   Copyright (c) 2024-2024 scofieldzhu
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

#ifndef __studio_document_h__
#define __studio_document_h__

#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <vector>
#include <QByteArray>
#include "agile_vision/core/tool_factory.h"
#include "studio_schema.h"

namespace agv::core {
    class Process;
    class Procedure;
    class Solution;
    class Tool;
}

namespace agv::studio {

    /// @brief 一帧演示结果；由工具沿拓扑序写入，UI 只读。
    struct FrameResult
    {
        int frame = 0;
        bool ok = true;
        double score = 0.0;
        int x = 0;
        int y = 0;
        int defects = 0;
        double width = 12.04;
        double elapsed_ms = 23.4;
        bool valid = false;
    };

    /// @brief 串联一帧内各工具产出的共享账本：capture 起帧、locate/measure/defect 填值、
    /// logic 汇总判定、output 收尾。真实视觉项目里这些值来自算法与设备，这里用确定性随机模拟。
    class FrameSimulator
    {
    public:
        void beginFrame();
        void finishFrame();
        void onLocate();
        void onMeasure();
        void onDefect();
        void onLogic();
        FrameResult result() const;

    private:
        double nextUnit();

        mutable std::mutex mutex_;
        FrameResult result_;
        int frame_counter_ = 1284;
        std::mt19937 rng_{20261205u};
    };

    /// @brief 工作台文档：拥有 Solution → Procedure → Process，画布节点即 Process 里的 Tool，
    /// 连线即 Tool 的 SinkPin 绑定。保存/打开走 AGV 拓扑序列化，参数走 Tool 属性表。
    class StudioDocument
    {
    public:
        StudioDocument();
        ~StudioDocument();
        StudioDocument(const StudioDocument&) = delete;
        StudioDocument& operator=(const StudioDocument&) = delete;

        void buildDefaultProject();
        void buildBlankProject();
        void clear();

        agv::core::Process* process() const;
        std::vector<agv::core::Tool*> tools() const;
        agv::core::Tool* findTool(const std::string& iid) const;
        agv::core::ToolSPtr createTool(const ToolSchema& schema, const std::string& iid, int x, int y);
        agv::core::ToolSPtr addTool(const ToolSchema& schema, int x, int y);
        void removeTool(const std::string& iid);
        bool connectTools(const std::string& from_id, const std::string& to_id);
        void disconnectTools(const std::string& from_id, const std::string& to_id);
        bool runFrame();
        FrameResult lastFrame() const;
        QByteArray serialize() const;
        bool load(const QByteArray& data);
        std::string uniqueName(const std::string& prefix) const;

    private:
        void initializeFactory();
        void connectByIndex(int from_index, int to_index);

        FrameSimulator simulator_;
        agv::core::ToolFactory factory_;
        std::unique_ptr<agv::core::Solution> solution_;
        agv::core::Procedure* procedure_ = nullptr;
        agv::core::Process* process_ = nullptr;
        int iid_seed_ = 0;
    };

}

#endif
