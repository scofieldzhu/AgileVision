/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: stable_topology.hpp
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

#ifndef __agile_vision_core_stable_topology_hpp__
#define __agile_vision_core_stable_topology_hpp__

#include <algorithm>
#include <cstddef>
#include <vector>

namespace agv::core::detail {

    /// @brief 对依赖图做稳定分层 Kahn：节点按下标升序初始化/进入后继层；返回 false 表示有环。
    /// @param node_count 节点总数
    /// @param outgoing 每个节点的后继下标列表（重复边按边计数，与入度一致）
    /// @param out_levels 输出每层节点下标（层内升序）；失败时清空
    inline bool BuildStableTopologyLevels(size_t node_count, const std::vector<std::vector<size_t>>& outgoing,
        std::vector<std::vector<size_t>>* out_levels)
    {
        if(out_levels == nullptr || outgoing.size() != node_count){
            return false;
        }
        out_levels->clear();
        std::vector<size_t> indegree(node_count, 0);
        for(size_t from = 0; from < node_count; ++from){
            for(const auto to : outgoing[from]){
                if(to >= node_count){
                    out_levels->clear();
                    return false;
                }
                ++indegree[to];
            }
        }
        std::vector<size_t> current;
        current.reserve(node_count);
        for(size_t i = 0; i < node_count; ++i){
            if(indegree[i] == 0){
                current.push_back(i);
            }
        }
        size_t visited = 0;
        while(!current.empty()){
            std::vector<size_t> level = current;
            out_levels->push_back(std::move(level));
            visited += current.size();
            std::vector<size_t> next;
            for(const auto i : current){
                for(const auto to : outgoing[i]){
                    if(--indegree[to] == 0){
                        next.push_back(to);
                    }
                }
            }
            std::sort(next.begin(), next.end());
            current.swap(next);
        }
        if(visited != node_count){
            out_levels->clear();
            return false;
        }
        return true;
    }

}

#endif
