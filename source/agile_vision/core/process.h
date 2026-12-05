/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: process.h  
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

#ifndef __agile_vision_core_process_h__
#define __agile_vision_core_process_h__

#include <atomic>
#include <mutex>
#include "agile_vision/basic/time_util.h"
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"

namespace agv::core {

    class ToolFactory;
    struct ExecutionScope;

    class AGV_CORE_API Process
    {
    public:
        using ToolList = std::vector<ToolSPtr>;
        using iterator = ToolList::iterator;
        using const_iterator = ToolList::const_iterator;
        iterator begin(){ return tools_.begin(); }
        const_iterator begin()const{ return tools_.begin(); }
        iterator end(){ return tools_.end(); }
        const_iterator end()const{ return tools_.end(); }
        ByteBuffer serializeToBytes()const;
        size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 从完整拓扑帧重建工具并重连 Pin；factory 为空时只能复用已存在的同 iid 工具。
        size_t loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory);
        /// @brief 默认执行入口：编译（或复用）执行计划后按**稳定拓扑序**串行执行。
        /// 有环或计划无法编译时拒绝执行并返回 false；无依赖的工具保持配置顺序。
        bool run();
        /// @brief 在给定执行作用域内运行；子过程复用它即可继承取消令牌与截止时间。
        bool run(ExecutionScope& scope);
        /// @brief 与 run() 等价（保留旧名）；计划已缓存，重复调用不会重建依赖图。
        bool runInTopologicalOrder();
        /// @brief 按配置顺序执行（旧语义逃生口）：不建图、不判环。
        bool runInConfiguredOrder();
        bool runInConfiguredOrder(ExecutionScope& scope);
        /// @brief 按依赖分层并行执行：同层工具并发，层间屏障等待全部完成。
        /// 同层工具互不依赖，因此不会同时写同一 DataBuffer；跨阶段读取由屏障建立 happens-before。
        bool runInParallelLayers();
        bool runInParallelLayers(ExecutionScope& scope);
        /// @brief 编译或复用执行计划；有环时返回 false。
        bool ensureExecutionPlan();
        /// @brief 递归校验本过程及全部子过程的执行计划；有环时返回 false。
        bool validateExecutionPlanRecursive();
        /// @brief 使执行计划失效；工具或连接发生变更后调用。
        void invalidateExecutionPlan();
        /// @brief 最近一次异步提交的工作号；用于等待/取消该过程（不参与序列化）。
        WkId lastWorkId()const{ return last_work_id_.load(); }
        void appendTool(ToolSPtr t);
        void insertTool(const_iterator pos, ToolSPtr t);
        ToolPtr findTool(const String& name, bool recursive)const;
        const_iterator findTool(ToolPtr t)const;
        bool existsTool(ToolPtr t)const;
        void removeTool(ToolPtr t);
        void removeTool(const_iterator pos);
        void removeTool(iterator pos);
        auto sizeOfTools()const{ return tools_.size(); }
        void setInterrupt(bool s);
        void setAlias(const String& s);
        const String& alias()const{ return alias_; }
        const std::string& iid()const{ return iid_; }
        // ---- 子过程：Process 直接拥有子图，工具按 iid 引用（方案 B） ----
        using ProcessSPtr = std::shared_ptr<Process>;
        using ProcessList = std::vector<ProcessSPtr>;
        size_t sizeOfChildProcesses()const{ return child_processes_.size(); }
        const ProcessList& childProcesses()const{ return child_processes_; }
        void appendChildProcess(ProcessSPtr p);
        void removeChildProcess(const std::string& iid);
        void clearChildProcesses();
        ProcessPtr findMutableChildProcess(const std::string& iid, bool recursive);
        ConstProcessPtr findChildProcess(const std::string& iid, bool recursive)const;
        void setActiveChildIid(const std::string& iid){ active_child_iid_ = iid; }
        const std::string& activeChildIid()const{ return active_child_iid_; }
        ConstProcessPtr getActiveChildProcess()const;
        ProcessPtr getActiveChildProcess();
        ConstProcessPtr parentProcess()const{ return parent_process_; }
        ProcessPtr parentProcess(){ return parent_process_; }
        Process* getMutableRootProcess();
        const Process* getRootProcess()const;
        explicit Process(const std::string& iid);
        ~Process();

    private:
        friend class Tool;
        friend class TopologyCodec;
        friend class Engine;
        void setLastWorkId(WkId w){ last_work_id_.store(w); }
        void setParentProcess(Process* p){ parent_process_ = p; }
        bool runTools(const std::vector<ToolPtr>& ordered_tools);
        /// @brief 调用方须持有 run_mutex_。
        bool runToolsLocked(const std::vector<ToolPtr>& ordered_tools, ExecutionScope* scope);
        /// @brief 调用方须持有 run_mutex_；按稳定 Kahn 分层生成计划。
        bool compileExecutionPlanLocked();
        ProcessList child_processes_;
        std::string active_child_iid_;
        Process* parent_process_ = nullptr;
        std::string iid_;
        String alias_{"null"};
        ToolList tools_;
        std::atomic<WkId> last_work_id_{kNullId};
        agv::Timestamp timestamp_ = {0};
        std::atomic_bool interrupt_ = false;
        std::mutex run_mutex_;
        // 执行计划：拓扑变更时置 dirty，下次执行前重建。
        std::atomic_bool plan_dirty_{true};
        std::vector<std::vector<ToolPtr>> plan_levels_;
    };

}

#endif

