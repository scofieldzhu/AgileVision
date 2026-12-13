#ifndef __agile_vision_core_solution_h__
#define __agile_vision_core_solution_h__

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"

namespace agv::core {

    struct WorkResult;
    class AbortToken;
    class ToolFactory;

    /// @brief 方案运行模式。
    enum class RunMode
    {
        kSingle,   // 每个根过程各执行一次
        kLoop      // 根过程反复执行，直到 stop()
    };

    /// @brief 运行参数：模式以及循环模式的轮次与间隔。执行一律异步提交给 Engine。
    struct RunOptions
    {
        RunMode mode = RunMode::kSingle;
        unsigned int max_cycles = 0;            // kLoop：0 表示无限循环
        std::chrono::milliseconds interval{0};  // kLoop：每轮结束后的间隔
        bool stop_on_failure = false;           // kLoop：单轮失败是否停止
    };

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
        /// @brief 单次运行：所有根过程各提交一次异步工作。
        void run();
        /// @brief 按 RunOptions 运行；kLoop 启动后台循环后立即返回。
        void run(const RunOptions& options);
        /// @brief 请求停止循环运行并等待循环线程退出；单次模式无效果。
        void stop();
        /// @brief 是否处于循环运行状态。
        bool isRunning()const;
        /// @brief 方案持有的异步执行引擎（供调用方自行 commit/wait，不提供同步执行语义）。
        Engine& engine(){ return *engine_; }
        const Engine& engine()const{ return *engine_; }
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
        void runSingle();
        void startLoop(const RunOptions& options);
        void joinLoopThreads();
        std::unique_ptr<Engine> engine_;
        // 每个根过程最近一次异步提交的工作号；同步执行不记录。
        std::map<std::string, WkId> work_ids_;
        std::vector<ProcessUPtr> process_list_;
        /// @brief 循环运行的停止信号与线程；单次运行不使用这些成员。
        std::atomic_bool loop_stop_{false};
        std::atomic_int loop_active_{0};
        std::mutex loop_mutex_;
        std::vector<std::thread> loop_threads_;
        std::vector<std::shared_ptr<AbortToken>> loop_tokens_;
    };

}

#endif
