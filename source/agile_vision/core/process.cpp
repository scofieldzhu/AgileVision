/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: process.cpp  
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
#include "process.h"
#include "engine.h"
#include "relationship_network.h"
#include "serialization_frame.h"
#include "topology_codec.h"
#include "tool.h"
#include "tool_factory.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/geometry/geometry.h"
#include <algorithm>
#include <future>
#include <ranges>
#include <unordered_map>
using namespace agv;

namespace agv::core {

    namespace
    {
        /// @brief 无外部 scope 时构造一个本地作用域（脱离 Solution/Engine 直接运行的场景）。
        ExecutionScope MakeLocalScope()
        {
            ExecutionScope scope;
            scope.abort = std::make_shared<AbortToken>();
            return scope;
        }
    }

    Process::Process(const std::string &iid)
        : iid_(iid)
    {
    }

    Process::~Process()
    {
    }

    void Process::appendChildProcess(ProcessSPtr p)
    {
        if(p && std::find(child_processes_.begin(), child_processes_.end(), p) == child_processes_.end()){
            child_processes_.push_back(p);
            p->setParentProcess(this);
        }
    }

    void Process::removeChildProcess(const std::string& iid)
    {
        auto it = std::find_if(child_processes_.begin(), child_processes_.end(), [&iid](const auto& p){
            return p != nullptr && p->iid() == iid;
        });
        if(it != child_processes_.end()){
            (*it)->setParentProcess(nullptr);
            child_processes_.erase(it);
        }
    }

    void Process::clearChildProcesses()
    {
        for(const auto& p : child_processes_){
            if(p != nullptr){
                p->setParentProcess(nullptr);
            }
        }
        child_processes_.clear();
        active_child_iid_.clear();
    }

    ConstProcessPtr Process::getActiveChildProcess() const
    {
        return const_cast<Process*>(this)->getActiveChildProcess();
    }

    ProcessPtr Process::getActiveChildProcess()
    {
        if(active_child_iid_.empty()){
            return nullptr;
        }
        auto it = std::find_if(child_processes_.begin(), child_processes_.end(), [this](const auto& p){
            return p != nullptr && p->iid() == active_child_iid_;
        });
        return it != child_processes_.end() ? it->get() : nullptr;
    }

    void Process::setAlias(const String& s)
    {
        alias_ = s;
    }

    ByteBuffer Process::serializeToBytes() const
    {
        return TopologyCodec::Write(*this);
    }

    size_t Process::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return TopologyCodec::Read(buffer, size, *this, nullptr);
    }

    size_t Process::loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory)
    {
        return TopologyCodec::Read(buffer, size, *this, factory);
    }

    bool Process::runTools(const std::vector<ToolPtr>& ordered_tools)
    {
        std::lock_guard __auto_lock(run_mutex_);
        return runToolsLocked(ordered_tools, nullptr);
    }

    bool Process::runToolsLocked(const std::vector<ToolPtr>& ordered_tools, ExecutionScope* scope)
    {
        if(scope != nullptr && (scope->isCancelled() || scope->isExpired())){
            AGV_LOG_WARN("Process:{} skipped, execution scope already cancelled or expired!", alias_);
            return false;
        }
        bool all_succeeded = true;
        for(auto* t : ordered_tools){
            if(t == nullptr){
                continue;
            }
            if(interrupt_.load()){
                break;
            }
            if(scope != nullptr && (scope->isCancelled() || scope->isExpired())){
                break;
            }
            // 先执行再聚合：直接写 s = s && t->run() 会因短路跳过失败工具之后的所有工具。
            const bool ok = scope != nullptr ? t->run(*scope) : t->run();
            if(!ok){
                all_succeeded = false;
            }
        }
        interrupt_.store(false);
        return all_succeeded;
    }

    bool Process::run()
    {
        auto scope = MakeLocalScope();
        return run(scope);
    }

    bool Process::run(ExecutionScope& scope)
    {
        std::lock_guard lk(run_mutex_);
        if(scope.isCancelled() || scope.isExpired()){
            return false;
        }
        if(!compileExecutionPlanLocked()){
            return false;
        }
        std::vector<ToolPtr> ordered_tools;
        ordered_tools.reserve(tools_.size());
        for(const auto& level : plan_levels_){
            for(auto* tool : level){
                ordered_tools.push_back(tool);
            }
        }
        return runToolsLocked(ordered_tools, &scope);
    }

    bool Process::runInTopologicalOrder()
    {
        return run();
    }

    bool Process::runInConfiguredOrder()
    {
        auto scope = MakeLocalScope();
        return runInConfiguredOrder(scope);
    }

    bool Process::runInConfiguredOrder(ExecutionScope& scope)
    {
        std::lock_guard lk(run_mutex_);
        if(scope.isCancelled() || scope.isExpired()){
            return false;
        }
        std::vector<ToolPtr> ordered_tools;
        ordered_tools.reserve(tools_.size());
        for(const auto& t : tools_){
            ordered_tools.push_back(t.get());
        }
        return runToolsLocked(ordered_tools, &scope);
    }

    bool Process::ensureExecutionPlan()
    {
        std::lock_guard lk(run_mutex_);
        return compileExecutionPlanLocked();
    }

    bool Process::validateExecutionPlanRecursive()
    {
        if(!ensureExecutionPlan()){
            return false;
        }
        std::vector<ProcessPtr> children;
        {
            std::lock_guard lk(run_mutex_);
            for(const auto& child : child_processes_){
                if(child != nullptr){
                    children.push_back(child.get());
                }
            }
        }
        // 子计划在释放本过程锁之后再校验，避免跨层加锁顺序问题。
        for(auto* child : children){
            if(child != nullptr && !child->validateExecutionPlanRecursive()){
                return false;
            }
        }
        return true;
    }

    void Process::invalidateExecutionPlan()
    {
        plan_dirty_.store(true);
    }

    bool Process::compileExecutionPlanLocked()
    {
        if(!plan_dirty_.load()){
            return true;
        }
        plan_levels_.clear();
        std::vector<ToolPtr> tools;
        tools.reserve(tools_.size());
        std::unordered_map<ConstToolPtr, size_t> index;
        index.reserve(tools_.size());
        for(const auto& tool : tools_){
            if(tool == nullptr){
                continue;
            }
            index.emplace(tool.get(), tools.size());
            tools.push_back(tool.get());
        }
        const size_t tool_count = tools.size();
        std::vector<size_t> indegree(tool_count, 0);
        std::vector<std::vector<size_t>> sinks(tool_count);
        for(size_t i = 0; i < tool_count; ++i){
            for(const auto& linkage : tools[i]->collectLinks()){
                const auto source = index.find(linkage.source);
                if(source == index.end()){
                    // 生产者不在本过程内：视为外部数据源，不参与本层排序。
                    continue;
                }
                sinks[source->second].push_back(i);
                ++indegree[i];
            }
        }
        // 稳定 Kahn：初始与每层都按工具在配置中的下标升序，保证无依赖工具保持配置顺序。
        std::vector<size_t> current;
        for(size_t i = 0; i < tool_count; ++i){
            if(indegree[i] == 0){
                current.push_back(i);
            }
        }
        size_t visited = 0;
        while(!current.empty()){
            std::vector<ToolPtr> level;
            level.reserve(current.size());
            for(const auto tool_index : current){
                level.push_back(tools[tool_index]);
            }
            plan_levels_.push_back(std::move(level));
            visited += current.size();
            std::vector<size_t> next;
            for(const auto tool_index : current){
                for(const auto sink_index : sinks[tool_index]){
                    if(--indegree[sink_index] == 0){
                        next.push_back(sink_index);
                    }
                }
            }
            std::sort(next.begin(), next.end());
            current.swap(next);
        }
        if(visited != tool_count){
            AGV_LOG_ERROR("Dataflow cycle detected in process:{}, execution plan rejected!", alias_);
            plan_levels_.clear();
            return false;
        }
        plan_dirty_.store(false);
        return true;
    }

    bool Process::runInParallelLayers()
    {
        auto scope = MakeLocalScope();
        return runInParallelLayers(scope);
    }

    bool Process::runInParallelLayers(ExecutionScope& scope)
    {
        std::lock_guard __auto_lock(run_mutex_);
        if(scope.isCancelled() || scope.isExpired()){
            return false;
        }
        if(!compileExecutionPlanLocked()){
            return false;
        }
        const auto& levels = plan_levels_;
        auto* engine = scope.engine;
        bool all_succeeded = true;
        for(const auto& level : levels){
            if(interrupt_.load() || scope.isCancelled() || scope.isExpired()){
                break;
            }
            // 每个槽位默认成功；只有实际执行失败才置 0（空槽不参与聚合）。
            std::vector<int> results(level.size(), 1);
            std::vector<size_t> slots;
            Engine::TaskBatch tasks;
            tasks.reserve(level.size());
            slots.reserve(level.size());
            for(size_t i = 0; i < level.size(); ++i){
                auto* tool = level[i];
                if(tool == nullptr){
                    continue;
                }
                tasks.push_back(
                    [tool, &results, i, &scope](){
                        try{
                            results[i] = tool->run(scope) ? 1 : 0;
                        }catch(const std::exception& e){
                            AGV_LOG_ERROR("Tool run failed with exception: {}", e.what());
                            results[i] = 0;
                        }catch(...){
                            AGV_LOG_ERROR("Tool run failed with unknown exception");
                            results[i] = 0;
                        }
                    }
                );
                slots.push_back(i);
            }
            // 有 engine 时走它的线程池（受并发上限约束）；没有 engine 时退化为 std::async。
            if(engine != nullptr){
                engine->runBatch(tasks);
            }else{
                std::vector<std::future<void>> futures;
                futures.reserve(tasks.size());
                for(size_t k = 0; k < tasks.size(); ++k){
                    try{
                        futures.push_back(std::async(std::launch::async, tasks[k]));
                    }catch(const std::exception& e){
                        AGV_LOG_ERROR("Start tool task failed: {}", e.what());
                        results[slots[k]] = 0;
                    }
                }
                for(auto& future : futures){
                    try{
                        future.get();
                    }catch(const std::exception& e){
                        AGV_LOG_ERROR("Parallel tool task failed: {}", e.what());
                    }catch(...){
                        AGV_LOG_ERROR("Parallel tool task failed with unknown exception");
                    }
                }
            }
            // 屏障：本层全部完成后才进入下一层，建立跨阶段的 happens-before。
            for(const int result : results){
                if(result == 0){
                    all_succeeded = false;
                }
            }
        }
        interrupt_.store(false);
        return all_succeeded;
    }

    void Process::appendTool(ToolSPtr t)
    {
        if(t && !existsTool(t.get())){
            tools_.push_back(t);
            t->setJoinedProcess(this);
            invalidateExecutionPlan();
        }
    }

    void Process::insertTool(const_iterator pos, ToolSPtr t)
    {
        if(t && !existsTool(t.get())){
            tools_.insert(pos, t);
            t->setJoinedProcess(this);
            invalidateExecutionPlan();
        }
    }

    ToolPtr Process::findTool(const String& name, bool recursive) const
    {
        if(!tools_.empty()){
            auto it = std::find_if(tools_.begin(), tools_.end(), [name](const auto& item){ return item->name() == name; });
            if(it != tools_.end()){
                return (*it).get();
            }
        }
        return nullptr;
    }

    Process::const_iterator Process::findTool(Tool *t) const
    {
        if(t && !tools_.empty()){
            return std::find_if(tools_.begin(), tools_.end(), [t](const auto& item){ return item.get() == t; });
        }
        return end();
    }

    bool Process::existsTool(Tool *t) const
    {
        return t && !tools_.empty() && std::find_if(tools_.begin(), tools_.end(), [t](const auto& item){ return item.get() == t; }) != tools_.end();
    }

    void Process::removeTool(ToolPtr t)
    {
        auto it = findTool(t);
        if(it != end()){
            t->setJoinedProcess(nullptr);
            tools_.erase(it);
            invalidateExecutionPlan();
        }        
    }

    void Process::removeTool(const_iterator pos)
    {
        if(pos != end()){
            auto t = *pos;
            t->setJoinedProcess(nullptr);
            tools_.erase(pos);
            invalidateExecutionPlan();
        }
    }

    void Process::removeTool(iterator pos)
    {
        if(pos != end()){
            auto t = *pos;
            t->setJoinedProcess(nullptr);
            tools_.erase(pos);
        }
    }

    void Process::setInterrupt(bool s)
    {
        interrupt_.store(s);
    }

    ProcessPtr Process::findMutableChildProcess(const std::string& iid, bool recursive)
    {
        return const_cast<ProcessPtr>(const_cast<const Process*>(this)->findChildProcess(iid, recursive));
    }

    ConstProcessPtr Process::findChildProcess(const std::string &iid, bool recursive) const
    {
        for(const auto& child : child_processes_){
            if(child != nullptr && child->iid() == iid){
                return child.get();
            }
        }
        if(recursive){
            for(const auto& child : child_processes_){
                if(child == nullptr){
                    continue;
                }
                if(auto found = child->findChildProcess(iid, true)){
                    return found;
                }
            }
        }
        return nullptr;
    }

    Process *Process::getMutableRootProcess()
    {
        return const_cast<Process*>(const_cast<const Process*>(this)->getRootProcess());
    }

    const Process* Process::getRootProcess() const
    {
        const Process* current = this;
        while(current->parent_process_ != nullptr){
            current = current->parent_process_;
        }
        return current;
    }

}
