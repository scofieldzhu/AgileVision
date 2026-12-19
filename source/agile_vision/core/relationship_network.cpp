/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: relationship_network.cpp  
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

#include "relationship_network.h"
#include "process.h"
#include "stable_topology.hpp"
#include "tool.h"
#include <unordered_map>

namespace agv::core {

    namespace
    {
        void CollectTools(ConstProcessPtr proc, bool recursive, std::vector<ConstToolPtr>& out)
        {
            if(proc == nullptr){
                return;
            }
            for(const auto& tool : *proc){
                if(tool != nullptr){
                    out.push_back(tool.get());
                }
            }
            if(recursive){
                // 子图挂在 Process 上，直接枚举其子过程，不再穿过工具。
                for(const auto& child : proc->child()){
                    CollectTools(child.get(), true, out);
                }
            }
        }
    }

    void RelationshipNetwork::buildFrom(ConstProcessPtr root)
    {
        buildFrom(root, true);
    }

    void RelationshipNetwork::buildFrom(ConstProcessPtr root, bool recursive)
    {
        dg_.clear();
        vertex_tools_.clear();
        std::vector<ConstToolPtr> tools;
        CollectTools(root, recursive, tools);
        for(const auto* tool : tools){
            addTool(tool);
        }
        for(const auto* tool : tools){
            for(const auto& linkage : tool->collectSinkLinkages()){
                makeRelationship(linkage);
            }
        }
    }

    bool RelationshipNetwork::topologicalSort(std::vector<ConstToolPtr>& out_order) const
    {
        out_order.clear();
        std::vector<std::vector<ToolPtr>> levels;
        if(!topologicalLevels(levels)){
            return false;
        }
        for(const auto& level : levels){
            for(auto* tool : level){
                out_order.push_back(tool);
            }
        }
        return true;
    }

    bool RelationshipNetwork::topologicalLevels(std::vector<std::vector<ToolPtr>>& out_levels) const
    {
        out_levels.clear();
        const size_t tool_count = vertex_tools_.size();
        if(tool_count == 0){
            return true;
        }
        std::unordered_map<std::string, size_t> index;
        index.reserve(tool_count);
        for(size_t i = 0; i < tool_count; ++i){
            index[vertex_tools_[i]->iid()] = i;
        }
        std::vector<std::vector<size_t>> outgoing(tool_count);
        for(size_t i = 0; i < tool_count; ++i){
            DGType::ArcInfoList out_arcs, in_arcs;
            dg_.getVertexArcs(vertex_tools_[i]->iid(), out_arcs, in_arcs);
            for(const auto& arc : out_arcs){
                const auto target = index.find(arc.target_vertex);
                if(target != index.end()){
                    outgoing[i].push_back(target->second);
                }
            }
        }
        std::vector<std::vector<size_t>> level_indices;
        if(!detail::BuildStableTopologyLevels(tool_count, outgoing, &level_indices)){
            return false;
        }
        out_levels.reserve(level_indices.size());
        for(const auto& level : level_indices){
            std::vector<ToolPtr> tools;
            tools.reserve(level.size());
            for(const auto node_index : level){
                // 图是只读派生视图，执行层需要可变 Tool 指针以调用 run()。
                tools.push_back(const_cast<ToolPtr>(vertex_tools_[node_index]));
            }
            out_levels.push_back(std::move(tools));
        }
        return true;
    }

    RelationshipNetwork::RelationshipNetwork()
    {
    }

    RelationshipNetwork::~RelationshipNetwork()
    {
    }

    bool RelationshipNetwork::checkCycle() const
    {
        return dg_.checkCycle();
    }

    void RelationshipNetwork::addTool(ConstToolPtr t)
    {
        if(t == nullptr || existTool(t)){
            return;
        }
        VertexData vd;
        vd.t = t;
        dg_.addVertex(t->iid(), vd);
        vertex_tools_.push_back(t);
    }

    bool RelationshipNetwork::existTool(ConstToolPtr t) const
    {
        return dg_.existVertex(t->iid());
    }

    void RelationshipNetwork::makeRelationship(const ToolLinkage& linkage)
    {
        if(!linkage.isValid()){
            return;
        }
        ArcData ad;
        ad.source_key = linkage.source_key;
        ad.sink_key = linkage.sink_key;
        dg_.addArc(linkage.source->iid(), linkage.sink->iid(), ad);
    }

    void RelationshipNetwork::breakRelationship()
    {
        dg_.clear();
        vertex_tools_.clear();
    }

    bool RelationshipNetwork::getToolRelationships(ConstToolPtr t, ToolLinkageList* source_links, ToolLinkageList* sink_links) const
    {
        if(t == nullptr || !dg_.existVertex(t->iid())){
            return false;
        }
        DGType::ArcInfoList out_arc_infos, in_arc_infos;
        dg_.getVertexArcs(t->iid(), out_arc_infos, in_arc_infos);
        if(source_links){
            for(const auto& out_arc_info : out_arc_infos){
                ToolLinkage tl;
                tl.source = t;
                tl.source_key = out_arc_info.data.source_key;

                VertexData vd;
                dg_.getVertexData(out_arc_info.target_vertex, vd);
                tl.sink = vd.t;
                tl.sink_key = out_arc_info.data.sink_key;
                source_links->push_back(std::move(tl));
            }
        }
        if(sink_links){
            for(const auto& in_arc_info : in_arc_infos){
                ToolLinkage tl;
                VertexData vd;
                dg_.getVertexData(in_arc_info.source_vertex, vd);
                tl.source = vd.t;
                tl.source_key = in_arc_info.data.source_key;

                tl.sink = t;
                tl.sink_key = in_arc_info.data.sink_key;
                sink_links->push_back(std::move(tl));
            }
        }
        return true;
    }

}
