#ifndef __agile_vision_core_solution_h__
#define __agile_vision_core_solution_h__

#include <chrono>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"

namespace agv::core {

    struct WorkResult;
    class ToolFactory;

    /// @brief 方案：拥有引擎与若干根过程（每个根过程即一条流程/画布）。
    /// 原 Procedure 层已删除，流程的 iid/alias/run 均由根 Process 自身承担。
    class AGV_CORE_API Solution
    {
    public:
        using ProcessUPtr = std::unique_ptr<Process>;
        using ProcessList = std::vector<ProcessUPtr>;
        using iterator = ProcessList::iterator;
        using const_iterator = ProcessList::const_iterator;
        iterator begin(){ return process_list_.begin(); }
        const_iterator begin()const{ return process_list_.begin(); }
        iterator end(){ return process_list_.end(); }
        const_iterator end()const{ return process_list_.end(); }
        ByteBuffer serializeToBytes()const;
        size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 从拓扑帧重建全部根过程；factory 提供工具类型的创建能力。
        size_t loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory);
        void run();
        /// @brief 按指定模式启动所有根过程；默认 run() 保持异步行为。
        void run(bool async_run);
        /// @brief 等待所有已提交根过程完成，超时上限对整批生效；无已提交工作时返回 true。
        bool waitAll(std::chrono::milliseconds timeout);
        /// @brief 协作式取消所有仍在运行的根过程。
        void cancelAll(bool wait_infinite);
        /// @brief 查询指定根过程最近一次已完成工作的结果。
        bool getWorkResult(const std::string& iid, WorkResult* out)const;
        ProcessPtr createProcess(const std::string& iid);
        ConstProcessPtr findProcess(const std::string& iid)const;
        void removeProcess(const std::string& iid);
        void removeProcess(const_iterator pos);
        void removeAll();
        auto numberOfProcesses()const{ return process_list_.size(); }
        Solution& operator=(const Solution&) = delete;

        explicit Solution(size_t max_run_thread_number);
        Solution(const Solution&) = delete;
        ~Solution();

    private:
        friend class TopologyCodec;
        std::unique_ptr<Engine> engine_;
        // 每个根过程最近一次异步提交的工作号；同步执行不记录。
        std::map<std::string, WkId> work_ids_;
        std::vector<ProcessUPtr> process_list_;
    };

}

#endif
