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
    struct RunThreadTask;

    namespace process_run_control
    {
        struct Access;
    }

    class AGV_CORE_API Process
    {
    public:
        using ToolList = std::vector<ToolUPtr>;
        using iterator = ToolList::iterator;
        using const_iterator = ToolList::const_iterator;
        /// @brief 非线程安全迭代器（兼容既有调用方）；跨线程访问请用 toolSnapshot()。
        iterator begin(){ return tools_.begin(); }
        const_iterator begin()const{ return tools_.begin(); }
        iterator end(){ return tools_.end(); }
        const_iterator end()const{ return tools_.end(); }
        /// @brief 在结构锁内复制工具指针列表，供 UI/遍历使用；指针生命周期仍以工具未被移除为准。
        std::vector<ToolPtr> toolSnapshot()const;
        ByteBuffer serializeToBytes()const;
        size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 从完整拓扑帧重建工具并重连 Pin；factory 为空时只能复用已存在的同 iid 工具。
        size_t loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory);
        /// @brief 本类不提供同步执行入口：执行统一由 Engine::commit 异步驱动。
        /// @brief 追加工具；执行期间或工具重复时拒绝并返回 false。
        bool appendTool(ToolUPtr t);
        /// @brief 接受派生类的默认 unique_ptr：释放后包成带删除器的 ToolUPtr（组合所有权转移）。
        template <typename T>
        bool appendTool(std::unique_ptr<T> t)
        {
            Tool* raw = t.release();
            return appendTool(ToolUPtr(raw, ToolDeleter{}));
        }
        /// @brief 在指定位置插入工具；执行期间拒绝并返回 false。
        bool insertTool(const_iterator pos, ToolUPtr t);
        ToolPtr findTool(const String& name, bool recursive)const;
        const_iterator findTool(ToolPtr t)const;
        bool existsTool(ToolPtr t)const;
        /// @brief 移除工具；执行期间或工具不存在时返回 false。
        bool removeTool(ToolPtr t);
        bool removeTool(const_iterator pos);
        bool removeTool(iterator pos);
        size_t sizeOfTools()const;
        /// @brief 是否正在执行（含并发提交的工作）；为 true 时结构编辑一律被拒绝。
        bool isExecuting()const{ return active_runs_.load() > 0; }
        /// @brief 本过程或任意后代过程是否有活动执行（执行中的子树不允许被重挂/移除/重载）。
        bool isExecutingInSubtree()const;
        void setAlias(const String& s);
        [[deprecated("Borrowed string reference; use aliasCopy()")]] const String& alias()const{ return alias_; }
        /// @brief 线程安全地复制别名；返回引用版本仅为兼容既有调用方。
        String aliasCopy()const;
        const std::string& iid()const{ return iid_; }
        // ---- 子过程：Process 共享持有子图（shared_ptr），工具按 iid 引用（方案 B） ----
        using ProcessSPtr = std::shared_ptr<Process>;
        using ProcessList = std::vector<ProcessSPtr>;
        size_t sizeOfChildren()const;
        ProcessList child()const;
        /// @brief 追加子过程；执行期间拒绝并返回 false。
        bool appendChild(ProcessSPtr p);
        /// @brief 移除子过程；执行期间或 iid 不存在时返回 false。
        bool removeChild(const std::string& iid);
        /// @brief 清空子过程；执行期间拒绝并返回 false。
        bool clearChildren();
        ConstProcessPtr findChild(const std::string& iid, bool recursive)const;
        /// @brief 非 const 重载：语义与 const 版本相同，返回可变指针（与 parent()/getRoot() 保持一致）。
        ProcessPtr findChild(const std::string& iid, bool recursive);
        ConstProcessPtr parent()const;
        ProcessPtr parent();
        Process* getRoot();
        const Process* getRoot()const;
        explicit Process(const std::string& iid);
        ~Process();

    private:
        friend class Tool;
        friend class TopologyCodec;
        friend class Engine;
        friend struct process_run_control::Access;
        friend struct RunThreadTask;
        /// @brief 引擎提交前预占过程：在真正执行前阻止另一个引擎提交同一过程。
        bool reserveWork(Engine* engine, WkId work_id);
        /// @brief 提交失败/引擎析构时释放尚未执行的预占。
        void releaseReservedWork(Engine* engine, WkId work_id);
        /// @brief 引擎工作线程入口：按 mode 执行本过程。
        bool execute(ExecutionScope& scope, ProcessRunMode mode);
        /// @brief 稳定拓扑序执行（默认）。
        bool executeTopological(ExecutionScope& scope);
        /// @brief 按配置顺序执行（不建图、不判环）。
        bool executeConfigured(ExecutionScope& scope);
        /// @brief 按依赖分层并行执行。
        bool executeParallelLayers(ExecutionScope& scope);
        /// @brief 编译或复用执行计划；有环时返回 false。
        bool ensureExecutionPlan();
        /// @brief 递归校验本过程及全部子过程的执行计划；有环时返回 false（Engine 循环入口使用）。
        bool validateExecutionPlanRecursive();
        /// @brief 使执行计划失效；工具/连接变更时由 Tool、TopologyCodec 或 Process 自身调用。
        void invalidateExecutionPlan();
        /// @brief 获取结构编辑权（structure_mutex_，递归锁）；有执行中的工作时返回 false，锁保持到 lock 析构。
        bool acquireStructureEdit(std::unique_lock<std::recursive_mutex>& lock);
        /// @brief 进程树级互斥量：保护 children_/parent_ 与整树结构操作（递归，可嵌套加锁）。
        static std::recursive_mutex& treeMutex();
        /// @brief 指定引擎提交的最近工作号；最近一次提交属于其他引擎时返回 kNullId。
        WkId lastWorkIdFor(const Engine* engine)const;
        void setLastWorkId(WkId w, Engine* engine);
        void setLastCompletedWork(WkId w, Engine* engine);
        bool isWorkCompleted(const Engine* engine, WkId w)const;
        void setParentProcess(Process* p){ parent_ = p; }
        /// @brief 调用方须持有 run_mutex_。
        bool runToolsLocked(const std::vector<ToolPtr>& ordered_tools, ExecutionScope* scope);
        /// @brief 调用方须持有 run_mutex_；按稳定 Kahn 分层生成计划。
        bool compileExecutionPlanLocked();
        ProcessList children_;
        Process* parent_ = nullptr;
        std::string iid_;
        String alias_{"null"};
        ToolList tools_;
        std::atomic<WkId> last_work_id_{kNullId};
        // 最近一次提交/执行所属引擎的唯一 id（防止 Engine 析构后地址复用 ABA）；active_engine_ 仅在 active_runs_ > 0 时非空。
        std::atomic<uint64_t> last_engine_id_{0};
        std::atomic<Engine*> active_engine_{nullptr};
        // 最近一次完成的工作（不随结果表淘汰消失），供按过程等待区分“已完成”与“从未提交”。
        std::atomic<WkId> last_completed_work_id_{kNullId};
        std::atomic<uint64_t> last_completed_engine_id_{0};
        agv::Timestamp timestamp_ = {0};
        std::mutex run_mutex_;
        // 结构编辑串行化：tools_/children_ 的修改都在此锁内完成（const 快照读取也用它）；
        // 递归锁允许整树序列化/重载在树级锁内逐层加锁。
        mutable std::recursive_mutex structure_mutex_;
        // 活动执行计数：>0 时拒绝结构编辑（并发提交可同时存在，由 run_mutex_ 串行执行）。
        std::atomic<int> active_runs_{0};
        // 执行计划：拓扑变更时置 dirty，下次执行前重建。
        std::atomic_bool plan_dirty_{true};
        std::vector<std::vector<ToolPtr>> plan_levels_;
        // 已提交但尚未进入 execute 的过程级预占（同一时刻至多一个），由 Engine 设置/消费/释放。
        // 放在成员末尾，避免改变既有成员的偏移（老插件内联方法仍按原偏移访问）。
        std::atomic<Engine*> reserved_engine_{nullptr};
        std::atomic<WkId> reserved_work_id_{kNullId};
    };

}

#endif

