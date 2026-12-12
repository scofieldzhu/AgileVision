/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: sync_procedure_tool.cpp
 *   Copyright (c) 2026 scofieldzhu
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
#include "sync_procedure_tool.h"

namespace agv::toolbox::sync_procedure {

    SyncProcedureTool::SyncProcedureTool(const std::string& iid)
        : Tool(iid)
    {
        // TODO(迁移): 迁入 stdtool/sync_procedure_tool.cpp 的 declareSinkPins / declareSourcePins / declareProperty。
    }

    SyncProcedureTool::~SyncProcedureTool()
    {
    }

    std::string SyncProcedureTool::getClsGuid() const
    {
        return kClsId;
    }

    bool SyncProcedureTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        (void)scope;
        // TODO(迁移): 迁入 Sync Procedure Tool 的算法逻辑。
        return true;
    }

    SyncProcedureToolInterface* AsSyncProcedureToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<SyncProcedureToolInterface*>(tool);
    }

}
