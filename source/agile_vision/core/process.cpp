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
#include "serialization_frame.h"
#include "stable_topology.hpp"
#include "topology_codec.h"
#include "tool.h"
#include "tool_factory.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/graphics/graphics.h"
#include <algorithm>
#include <ranges>
#include <unordered_map>
#include <unordered_set>
using namespace agv;

namespace agv::core {

    Process::Process(const std::string &iid)
        : iid_(iid)
    {
    }

    WkId Process::lastWorkIdFor(const Engine* engine) const
    {
        if(engine == nullptr){
            return kNullId;
        }
        return last_engine_id_.load() == engine->id() ? last_work_id_.load() : kNullId;
    }

    void Process::setLastWorkId(WkId w, Engine* engine)
    {
        last_engine_id_.store(engine != nullptr ? engine->id() : 0);
        last_work_id_.store(w);
    }

    void Process::setLastCompletedWork(WkId w, Engine* engine)
    {
        last_completed_engine_id_.store(engine != nullptr ? engine->id() : 0);
        last_completed_work_id_.store(w);
    }

    bool Process::isWorkCompleted(const Engine* engine, WkId w) const
    {
        return engine != nullptr && last_completed_engine_id_.load() == engine->id()
            && last_completed_work_id_.load() == w;
    }

    Process::~Process()
    {
        // 子过程可能被外部 shared_ptr 继续持有：销毁父过程前解除其父指针，避免悬垂 parent_。
        std::lock_guard tree_lock(treeMutex());
        for(auto& child : children_){
            if(child != nullptr){
                child->setParentProcess(nullptr);
            }
        }
        children_.clear();
    }

    std::recursive_mutex& Process::treeMutex()
    {
        static std::recursive_mutex mutex;
        return mutex;
    }

    bool Process::appendChild(ProcessSPtr p)
    {
        // 树级锁先于结构锁：所有 children_/parent_ 修改都在树锁内完成。
        std::lock_guard tree_lock(treeMutex());
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        if(p == nullptr || p.get() == this || std::find(children_.begin(), children_.end(), p) != children_.end()){
            return false;
        }
        // 执行中的子树不允许被重新挂载：否则执行期可见的根/祖先关系会变化。
        if(p->isExecutingInSubtree()){
            AGV_LOG_WARN("Process:{} or its subtree is running, append rejected", p->iid());
            return false;
        }
        // 过程 iid 是查找/等待/调度的键：合并两棵树前要求各自内部无重复且彼此无交集。
        const auto collect_subtree = [](const auto& self, const Process* node, std::unordered_set<std::string>& out) -> bool{
            if(node == nullptr){
                return true;
            }
            if(!out.insert(node->iid()).second){
                return false;
            }
            for(const auto& child : node->child()){
                if(child != nullptr && !self(self, child.get(), out)){
                    return false;
                }
            }
            return true;
        };
        std::unordered_set<std::string> existing_iids;
        const Process* root = this;
        while(root->parent_ != nullptr){
            root = root->parent_;
        }
        if(!collect_subtree(collect_subtree, root, existing_iids)){
            AGV_LOG_WARN("Existing process tree already has duplicate iids, append rejected");
            return false;
        }
        std::unordered_set<std::string> new_iids;
        if(!collect_subtree(collect_subtree, p.get(), new_iids)){
            AGV_LOG_WARN("Process:{} subtree has duplicate iids, append rejected", p->iid());
            return false;
        }
        for(const auto& iid : new_iids){
            if(existing_iids.contains(iid)){
                AGV_LOG_WARN("Process iid:{} already exists in tree, append rejected", iid);
                return false;
            }
        }
        // 严格树：子过程只能有一个父过程（共享持有只用于延长生命周期，不代表可多挂）。
        if(p->parent_ != nullptr){
            AGV_LOG_WARN("Process:{} already has parent:{}, cannot append to:{}", p->iid(), p->parent_->iid(), iid_);
            return false;
        }
        // 拒绝把祖先挂成自己的子过程（否则成环）。
        for(const Process* ancestor = this->parent_; ancestor != nullptr; ancestor = ancestor->parent_){
            if(ancestor == p.get()){
                AGV_LOG_WARN("Process:{} is an ancestor of:{}, append rejected", p->iid(), iid_);
                return false;
            }
        }
        children_.push_back(p);
        p->setParentProcess(this);
        return true;
    }

    bool Process::removeChild(const std::string& iid)
    {
        std::lock_guard tree_lock(treeMutex());
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        auto it = std::find_if(children_.begin(), children_.end(), [&iid](const auto& p){
            return p != nullptr && p->iid() == iid;
        });
        if(it == children_.end()){
            return false;
        }
        if((*it)->isExecutingInSubtree()){
            AGV_LOG_WARN("Process:{} subtree is running, removeChild rejected", (*it)->iid());
            return false;
        }
        (*it)->setParentProcess(nullptr);
        children_.erase(it);
        return true;
    }

    bool Process::clearChildren()
    {
        std::lock_guard tree_lock(treeMutex());
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        for(const auto& p : children_){
            if(p != nullptr && p->isExecutingInSubtree()){
                AGV_LOG_WARN("Process:{} subtree is running, clearChildren rejected", p->iid());
                return false;
            }
        }
        for(const auto& p : children_){
            if(p != nullptr){
                p->setParentProcess(nullptr);
            }
        }
        children_.clear();
        return true;
    }

    void Process::setAlias(const String& s)
    {
        std::lock_guard lk(structure_mutex_);
        alias_ = s;
    }

    ByteBuffer Process::serializeToBytes() const
    {
        std::lock_guard tree_lock(treeMutex());
        std::lock_guard lk(structure_mutex_);
        return TopologyCodec::Write(*this);
    }

    size_t Process::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return loadBytes(buffer, size, nullptr);
    }

    size_t Process::loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory)
    {
        std::lock_guard tree_lock(treeMutex());
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return 0;
        }
        if(isExecutingInSubtree()){
            AGV_LOG_WARN("Process:{} subtree is running, load rejected", alias_);
            return 0;
        }
        return TopologyCodec::Read(buffer, size, *this, factory);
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
            if(scope != nullptr && (scope->isCancelled() || scope->isExpired())){
                break;
            }
            // 先执行再聚合：直接写 s = s && t->run() 会因短路跳过失败工具之后的所有工具。
            const bool ok = scope != nullptr ? t->run(*scope) : t->run();
            if(!ok){
                all_succeeded = false;
            }
        }
        return all_succeeded;
    }

    bool Process::reserveWork(Engine* engine, WkId work_id)
    {
        if(engine == nullptr || work_id == kNullId){
            return false;
        }
        std::lock_guard tree_lock(treeMutex());
        std::lock_guard lk(structure_mutex_);
        if(reserved_engine_.load() != nullptr){
            AGV_LOG_WARN("Process:{} already has a pending work submission, reservation rejected", iid_);
            return false;
        }
        const auto* active = active_engine_.load();
        if(active != nullptr && active != engine){
            AGV_LOG_ERROR("Process:{} is already running in another engine, reservation rejected", iid_);
            return false;
        }
        reserved_engine_.store(engine);
        reserved_work_id_.store(work_id);
        return true;
    }

    void Process::releaseReservedWork(Engine* engine, WkId work_id)
    {
        std::lock_guard tree_lock(treeMutex());
        std::lock_guard lk(structure_mutex_);
        if(reserved_engine_.load() == engine && reserved_work_id_.load() == work_id){
            reserved_work_id_.store(kNullId);
            reserved_engine_.store(nullptr);
        }
    }

    bool Process::execute(ExecutionScope& scope, ProcessRunMode mode)
    {
        // 统一约束：Process 只能由 Engine 驱动执行（含内联子过程），没有引擎一律拒绝。
        if(scope.engine == nullptr){
            AGV_LOG_ERROR("Process:{} execution requires an engine", iid_);
            return false;
        }
        // 登记活动执行：与树/结构编辑共用 treeMutex → structure_mutex 锁序，
        // 使“检查子树是否在运行”和“开始运行”之间不存在竞态窗口。
        {
            std::lock_guard tree_lock(treeMutex());
            std::lock_guard lk(structure_mutex_);
            const auto* reserved_engine = reserved_engine_.load();
            if(reserved_engine != nullptr){
                if(reserved_engine != scope.engine || reserved_work_id_.load() != scope.root_work_id){
                    AGV_LOG_ERROR("Process:{} has a different pending work reservation, execution rejected", iid_);
                    return false;
                }
                reserved_work_id_.store(kNullId);
                reserved_engine_.store(nullptr);
            }
            const auto* active_engine = active_engine_.load();
            if(active_engine != nullptr && active_engine != scope.engine){
                AGV_LOG_ERROR("Process:{} is already running in another engine, execution rejected", iid_);
                return false;
            }
            if(active_engine == nullptr){
                active_engine_.store(scope.engine);
            }
            ++active_runs_;
        }
        struct ActiveRunGuard
        {
            std::atomic<int>& count;
            std::atomic<Engine*>& engine;
            std::recursive_mutex& structure_mutex;
            ~ActiveRunGuard()
            {
                std::lock_guard lk(structure_mutex);
                if(count.fetch_sub(1) == 1){
                    engine.store(nullptr);
                }
            }
        };
        const ActiveRunGuard run_guard{active_runs_, active_engine_, structure_mutex_};
        switch(mode){
            case ProcessRunMode::kConfiguredOrder:
                return executeConfigured(scope);
            case ProcessRunMode::kParallelLayers:
                return executeParallelLayers(scope);
            case ProcessRunMode::kTopological:
            default:
                return executeTopological(scope);
        }
    }

    bool Process::executeTopological(ExecutionScope& scope)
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

    bool Process::executeConfigured(ExecutionScope& scope)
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
        std::lock_guard rk(run_mutex_);
        std::lock_guard sk(structure_mutex_);
        return compileExecutionPlanLocked();
    }

    bool Process::validateExecutionPlanRecursive()
    {
        if(!ensureExecutionPlan()){
            return false;
        }
        ProcessList children;
        {
            std::lock_guard tree_lock(treeMutex());
            std::lock_guard lk(structure_mutex_);
            children = children_;
        }
        // 子计划在释放本过程锁之后再校验，避免跨层加锁顺序问题。
        for(const auto& child : children){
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
        std::vector<std::vector<size_t>> outgoing(tool_count);
        for(size_t i = 0; i < tool_count; ++i){
            for(const auto& linkage : tools[i]->collectSinkLinkages()){
                const auto source = index.find(linkage.source);
                if(source == index.end()){
                    // 生产者不在本过程内：视为外部数据源，不参与本层排序。
                    continue;
                }
                outgoing[source->second].push_back(i);
            }
        }
        std::vector<std::vector<size_t>> levels;
        if(!detail::BuildStableTopologyLevels(tool_count, outgoing, &levels)){
            AGV_LOG_ERROR("Dataflow cycle detected in process:{}, execution plan rejected!", alias_);
            plan_levels_.clear();
            return false;
        }
        plan_levels_.clear();
        plan_levels_.reserve(levels.size());
        for(const auto& level_indices : levels){
            std::vector<ToolPtr> level;
            level.reserve(level_indices.size());
            for(const auto tool_index : level_indices){
                level.push_back(tools[tool_index]);
            }
            plan_levels_.push_back(std::move(level));
        }
        plan_dirty_.store(false);
        return true;
    }

    bool Process::executeParallelLayers(ExecutionScope& scope)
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
            if(scope.isCancelled() || scope.isExpired()){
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
            // 统一经引擎线程池（受并发上限约束）；调用本身在池线程内时 runBatch 退化为顺序执行。
            if(!engine->runBatch(tasks)){
                AGV_LOG_WARN("Process:{} engine is stopping, parallel layer executed inline", iid_);
            }
            // 屏障：本层全部完成后才进入下一层，建立跨阶段的 happens-before。
            for(const int result : results){
                if(result == 0){
                    all_succeeded = false;
                }
            }
        }
        return all_succeeded;
    }

    bool Process::appendTool(ToolUPtr t)
    {
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        if(t == nullptr || existsTool(t.get())){
            return false;
        }
        const std::string& new_iid = t->iid();
        const bool duplicate_iid = std::any_of(tools_.begin(), tools_.end(), [&new_iid](const auto& item){
            return item != nullptr && item->iid() == new_iid;
        });
        if(duplicate_iid){
            AGV_LOG_WARN("Tool iid:{} already exists in process:{}, append rejected", new_iid, iid_);
            return false;
        }
        Tool* raw = t.get();
        tools_.push_back(std::move(t));
        raw->setHostProcess(this);
        invalidateExecutionPlan();
        return true;
    }

    bool Process::insertTool(const_iterator pos, ToolUPtr t)
    {
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        if(t == nullptr || existsTool(t.get())){
            return false;
        }
        const std::string& new_iid = t->iid();
        const bool duplicate_iid = std::any_of(tools_.begin(), tools_.end(), [&new_iid](const auto& item){
            return item != nullptr && item->iid() == new_iid;
        });
        if(duplicate_iid){
            AGV_LOG_WARN("Tool iid:{} already exists in process:{}, insert rejected", new_iid, iid_);
            return false;
        }
        Tool* raw = t.get();
        tools_.insert(pos, std::move(t));
        raw->setHostProcess(this);
        invalidateExecutionPlan();
        return true;
    }

    ToolPtr Process::findTool(const String& name, bool recursive) const
    {
        std::lock_guard tree_lock(treeMutex());
        std::lock_guard lk(structure_mutex_);
        if(!tools_.empty()){
            auto it = std::find_if(tools_.begin(), tools_.end(), [name](const auto& item){ return item->name() == name; });
            if(it != tools_.end()){
                return (*it).get();
            }
        }
        if(recursive){
            for(const auto& child : children_){
                if(child != nullptr){
                    if(auto found = child->findTool(name, true)){
                        return found;
                    }
                }
            }
        }
        return nullptr;
    }

    Process::const_iterator Process::findTool(Tool *t) const
    {
        std::lock_guard lk(structure_mutex_);
        if(t && !tools_.empty()){
            return std::find_if(tools_.begin(), tools_.end(), [t](const auto& item){ return item.get() == t; });
        }
        return end();
    }

    bool Process::existsTool(Tool *t) const
    {
        std::lock_guard lk(structure_mutex_);
        return t && !tools_.empty() && std::find_if(tools_.begin(), tools_.end(), [t](const auto& item){ return item.get() == t; }) != tools_.end();
    }

    bool Process::removeTool(ToolPtr t)
    {
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        auto it = findTool(t);
        if(it == tools_.end()){
            return false;
        }
        Tool* raw = it->get();
        raw->setHostProcess(nullptr);
        tools_.erase(it);
        invalidateExecutionPlan();
        return true;
    }

    bool Process::removeTool(const_iterator pos)
    {
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        if(pos == tools_.end()){
            return false;
        }
        Tool* raw = pos->get();
        raw->setHostProcess(nullptr);
        tools_.erase(pos);
        invalidateExecutionPlan();
        return true;
    }

    bool Process::removeTool(iterator pos)
    {
        std::unique_lock<std::recursive_mutex> lock;
        if(!acquireStructureEdit(lock)){
            return false;
        }
        if(pos == tools_.end()){
            return false;
        }
        Tool* raw = pos->get();
        raw->setHostProcess(nullptr);
        tools_.erase(pos);
        invalidateExecutionPlan();
        return true;
    }

    bool Process::acquireStructureEdit(std::unique_lock<std::recursive_mutex>& lock)
    {
        lock = std::unique_lock<std::recursive_mutex>(structure_mutex_);
        if(active_runs_.load() > 0){
            AGV_LOG_WARN("Process:{} is running, structure edit rejected", alias_);
            return false;
        }
        return true;
    }

    ProcessPtr Process::findChild(const std::string& iid, bool recursive)
    {
        return const_cast<ProcessPtr>(const_cast<const Process*>(this)->findChild(iid, recursive));
    }

    ConstProcessPtr Process::findChild(const std::string &iid, bool recursive) const
    {
        std::lock_guard tree_lock(treeMutex());
        for(const auto& child : children_){
            if(child != nullptr && child->iid() == iid){
                return child.get();
            }
        }
        if(recursive){
            for(const auto& child : children_){
                if(child == nullptr){
                    continue;
                }
                if(auto found = child->findChild(iid, true)){
                    return found;
                }
            }
        }
        return nullptr;
    }

    size_t Process::sizeOfTools()const
    {
        std::lock_guard lk(structure_mutex_);
        return tools_.size();
    }

    bool Process::isExecutingInSubtree()const
    {
        std::lock_guard tree_lock(treeMutex());
        if(active_runs_.load() > 0){
            return true;
        }
        for(const auto& child : children_){
            if(child != nullptr && child->isExecutingInSubtree()){
                return true;
            }
        }
        return false;
    }

    size_t Process::sizeOfChildren()const
    {
        std::lock_guard tree_lock(treeMutex());
        return children_.size();
    }

    Process::ProcessList Process::child()const
    {
        std::lock_guard tree_lock(treeMutex());
        return children_;
    }

    ProcessPtr Process::parent()
    {
        std::lock_guard tree_lock(treeMutex());
        return parent_;
    }

    ConstProcessPtr Process::parent()const
    {
        std::lock_guard tree_lock(treeMutex());
        return parent_;
    }

    String Process::aliasCopy()const
    {
        std::lock_guard lk(structure_mutex_);
        return alias_;
    }

    std::vector<ToolPtr> Process::toolSnapshot()const
    {
        std::lock_guard lk(structure_mutex_);
        std::vector<ToolPtr> tools;
        tools.reserve(tools_.size());
        for(const auto& tool : tools_){
            tools.push_back(tool.get());
        }
        return tools;
    }

    Process *Process::getRoot()
    {
        return const_cast<Process*>(const_cast<const Process*>(this)->getRoot());
    }

    const Process* Process::getRoot() const
    {
        std::lock_guard tree_lock(treeMutex());
        const Process* current = this;
        while(current->parent_ != nullptr){
            current = current->parent_;
        }
        return current;
    }

}
