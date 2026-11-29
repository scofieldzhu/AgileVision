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
#include <future>
#include <ranges>
#include "process.h"
#include "topology_codec.h"
#include "tool.h"
#include "tool_factory.h"
#include "relationship_network.h"
#include "serialization_frame.h"
#include "agile_vision/geometry/geometry.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/basic/log_service.h"
using namespace agv;

namespace agv::core {
    Process::Process(const std::string &iid)
        : iid_(iid)
    {
    }

    Process::~Process()
    {
    }

    void Process::setManager(ProcessManager* t)
    {
        manager_ = t;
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
        bool all_succeeded = true;
        run_context_.is_running = true;
        for(auto* t : ordered_tools){
            if(t == nullptr){
                continue;
            }
            if(interrupt_.load()){
                break;
            }
            // 先执行再聚合：直接写 s = s && t->run() 会因短路跳过失败工具之后的所有工具。
            if(!t->run()){
                all_succeeded = false;
            }
        }
        run_context_.is_running = false;
        interrupt_.store(false);
        return all_succeeded;
    }

    bool Process::run()
    {
        std::vector<ToolPtr> ordered_tools;
        ordered_tools.reserve(tools_.size());
        for(const auto& t : tools_){
            ordered_tools.push_back(t.get());
        }
        return runTools(ordered_tools);
    }

    bool Process::runInTopologicalOrder()
    {
        RelationshipNetwork network;
        network.buildFrom(this, false);
        if(network.checkCycle()){
            AGV_LOG_ERROR("Dataflow cycle detected in process:{}, refuse topological run!", alias_);
            return false;
        }
        std::vector<ConstToolPtr> sorted_tools;
        network.topologicalSort(sorted_tools);
        std::vector<ToolPtr> ordered_tools;
        ordered_tools.reserve(sorted_tools.size());
        for(const auto* tool : sorted_tools){
            ordered_tools.push_back(const_cast<ToolPtr>(tool));
        }
        return runTools(ordered_tools);
    }

    bool Process::runInParallelLayers()
    {
        std::lock_guard __auto_lock(run_mutex_);
        RelationshipNetwork network;
        network.buildFrom(this, false);
        if(network.checkCycle()){
            AGV_LOG_ERROR("Dataflow cycle detected in process:{}, refuse parallel run!", alias_);
            return false;
        }
        std::vector<std::vector<ToolPtr>> levels;
        if(!network.topologicalLevels(levels)){
            AGV_LOG_ERROR("Topological layering failed in process:{}!", alias_);
            return false;
        }
        bool all_succeeded = true;
        run_context_.is_running = true;
        for(const auto& level : levels){
            if(interrupt_.load()){
                break;
            }
            std::vector<std::future<bool>> results;
            results.reserve(level.size());
            for(auto* tool : level){
                if(tool == nullptr){
                    continue;
                }
                try
                {
                    results.push_back(std::async(std::launch::async, [tool](){
                        try
                        {
                            return tool->run();
                        }
                        catch(const std::exception& e)
                        {
                            AGV_LOG_ERROR("Tool run failed with exception: {}", e.what());
                            return false;
                        }
                        catch(...)
                        {
                            AGV_LOG_ERROR("Tool run failed with unknown exception");
                            return false;
                        }
                    }));
                }
                catch(const std::exception& e)
                {
                    AGV_LOG_ERROR("Start tool task failed: {}", e.what());
                    all_succeeded = false;
                }
            }
            // 屏障：本层全部完成后才进入下一层，建立跨阶段的 happens-before。
            for(auto& future : results){
                bool ok = false;
                try
                {
                    ok = future.get();
                }
                catch(const std::exception& e)
                {
                    AGV_LOG_ERROR("Parallel tool task failed: {}", e.what());
                }
                catch(...)
                {
                    AGV_LOG_ERROR("Parallel tool task failed with unknown exception");
                }
                if(!ok){
                    all_succeeded = false;
                }
            }
        }
        run_context_.is_running = false;
        interrupt_.store(false);
        return all_succeeded;
    }

    void Process::appendTool(ToolSPtr t)
    {
        if(t && !existsTool(t.get())){
            tools_.push_back(t);
            t->setJoinedProcess(this);
        }
    }

    void Process::insertTool(const_iterator pos, ToolSPtr t)
    {
        if(t && !existsTool(t.get())){
            tools_.insert(pos, t);
            t->setJoinedProcess(this);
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
        }        
    }

    void Process::removeTool(const_iterator pos)
    {
        if(pos != end()){
            auto t = *pos;
            t->setJoinedProcess(nullptr);
            tools_.erase(pos);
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
        if(!recursive){
            return this->iid() == iid ? this : nullptr;
        }
        for(auto t : tools_){
            auto mgr = t->getMutableProcessManager();
            if(mgr){
                auto target_proc = mgr->findProcess(iid, recursive);
                if(target_proc){
                    return target_proc;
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
        if(manager_ == nullptr){
            return this;
        }
        auto parent = manager_->owner()->joinedProcess();
        while(parent){
            if(parent->manager_ == nullptr){
                return parent;
            }
            parent = parent->manager_->owner()->joinedProcess();
        }
        return nullptr;
    }

}
