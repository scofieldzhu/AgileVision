/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: engine.h  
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

#ifndef __agile_vision_core_engine_h__
#define __agile_vision_core_engine_h__

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "agile_vision/basic/id_seed.hpp"
#include "agile_vision/basic/thread_pool.h"
#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/execution_scope.h"

namespace agv::core {

    /// @brief 一次工作执行的可观测结果，由 Engine 的回调与结果查询共同承载。
    struct WorkResult
    {
        WkId work_id = kNullId;
        bool success = false;
        bool cancelled = false;
        std::string error;
        std::chrono::milliseconds elapsed{0};
    };

    /// @brief 一次提交的结果句柄：结果由 shared_future 持有，不受结果表容量淘汰影响。
    struct WorkHandle
    {
        WkId work_id = kNullId;
        std::shared_future<WorkResult> result;
        bool isValid()const{ return work_id != kNullId; }
    };

    /// @brief 循环执行参数：轮数上限（0 表示无限）、每轮间隔与失败是否停止。
    struct AGV_CORE_API LoopOptions
    {
        unsigned int max_cycles = 0;
        std::chrono::milliseconds interval{0};
        bool stop_on_failure = false;
    };

    class AGV_CORE_API Engine 
    {
    public:        
        using FinishCallback = std::function<void(WkId)>; // 旧回调签名，保留兼容
        using ResultCallback = std::function<void(const WorkResult&)>;
        WkId get(ProcessPtr p)const;
        /// @brief 提交异步工作；parent 非空时新工作的取消令牌挂到父令牌上（父取消→子取消）。
        WkId commit(ProcessPtr p, FinishCallback cb, const ExecutionScope* parent = nullptr,
            ProcessRunMode mode = ProcessRunMode::kTopological);
        WkId commit(ProcessPtr p, ResultCallback cb, const ExecutionScope* parent = nullptr,
            ProcessRunMode mode = ProcessRunMode::kTopological);
        /// @brief 提交并返回结果句柄；结果随句柄生命周期保留，不受结果表淘汰影响。提交失败时 work_id 为 kNullId、result 无效。
        WorkHandle commitWithResult(ProcessPtr p, const ExecutionScope* parent = nullptr,
            ProcessRunMode mode = ProcessRunMode::kTopological);
        void cancel(WkId w, bool wait_infinite);
        enum class WaitResult{
            kOk,        // 已完成（等待命中或提交后已结束）
            kTimeout,   // 仍在运行且超过等待时长
            kNotFound,  // 工作从未提交
            kUnk
        };
        /// @brief 等待工作完成；结果表只保留最近 kDefaultMaxCompletedResults 条（可配置），被淘汰的旧工作返回 kNotFound。
        WaitResult wait(WkId w, std::chrono::milliseconds timeout);
        /// @brief 查询已完成工作的结果；未找到（未提交或结果已被淘汰）时返回 false，不消费结果。长期保留请用 commitWithResult。
        bool getResult(WkId w, WorkResult* out)const;
        bool exist(WkId w)const;
        /// @brief 在后台线程循环执行 process：每轮 commit 并等待完成，直到 stopLoop、达到 max_cycles 或失败停止。
        bool startLoop(ProcessPtr p, const LoopOptions& options = LoopOptions());
        /// @brief 停止并回收指定过程的循环线程；未在循环时无效果。
        void stopLoop(ProcessPtr p);
        /// @brief 指定过程是否仍在循环执行。
        bool isLooping(ProcessPtr p)const;
        /// @brief 等待循环结束（自然结束或 stopLoop），超时返回 false。
        bool waitLoop(ProcessPtr p, std::chrono::milliseconds timeout)const;
        using TaskBatch = std::vector<std::function<void()>>;
        /// @brief 在调用线程阻塞，直到全部任务执行完成。
        /// 在池自己的工作线程内调用会退化为顺序执行（预期路径），避免同池等待造成线程饥饿。
        /// 返回 false 仅表示线程池正在停止、任务改为在调用线程就地执行。
        bool runBatch(const TaskBatch& tasks);
        static constexpr size_t kDefaultMaxCompletedResults = 4096;
        /// @brief Engine 实例唯一标识（单调递增，不随地址复用而改变），用于过程记录最近工作的所属引擎。
        uint64_t id()const{ return id_; }
        explicit Engine(size_t max_thread_number, size_t max_completed_results = kDefaultMaxCompletedResults);
        /// @brief 析构 Engine；禁止在自身 worker / 循环线程内析构（检测到会 fail-fast terminate）。
        ~Engine();

    private:
        friend struct RunThreadTask;
        struct Work
        {
            ProcessPtr process = nullptr;
            ProcessRunMode mode = ProcessRunMode::kTopological;
            FinishCallback finish_callback; // 旧回调，仅在没有结果回调时触发
            ResultCallback result_callback;
            std::atomic_bool cancelled{false};
            // 正在执行该工作的线程 id，用于 cancel() 识别"等待自己"的死锁。
            std::atomic<std::thread::id> runner_id{};
            // 本次执行的作用域（引擎 / 取消令牌 / 截止时间），随任务下传给过程与工具。
            // 值成员：Work 本身在堆上，scope 没有跨 Work 共享的需求，省一次分配。
            ExecutionScope scope;
            std::promise<WorkResult> prm;
            std::shared_future<WorkResult> fut;
        };
        using WorkSPtr = std::shared_ptr<Work>;
        using WorkTableType = std::map<WkId, WorkSPtr>;
        using ResultTableType = std::map<WkId, WorkResult>;
        void recordResult(WkId w, const WorkResult& result); // 调用方须持 running_work_table_mutex_
        /// @brief 提交实现：out_future 非空时回写结果句柄（供 commitWithResult 持有）。
        WkId submit(ProcessPtr p, FinishCallback finish_cb, ResultCallback result_cb, const ExecutionScope* parent,
            ProcessRunMode mode, std::shared_future<WorkResult>* out_future);
        struct LoopSession
        {
            std::thread worker;
            std::shared_ptr<AbortToken> token;
            std::atomic_bool active{true};
            // 间隔等待可被 stopLoop/析构立即唤醒，避免长 interval 拖住停止与回收。
            std::mutex wait_mutex;
            std::condition_variable wait_cv;
        };
        using LoopTableType = std::map<ProcessPtr, std::shared_ptr<LoopSession>>;
        mutable std::mutex loop_mutex_;
        LoopTableType loop_table_;
        WorkTableType running_work_table_;
        ResultTableType completed_results_;
        size_t max_completed_results_ = kDefaultMaxCompletedResults;
        mutable std::mutex running_work_table_mutex_;
        agv::IdSeed<WkId> work_id_seed_{0};
        // 线程池最后声明：析构时先 stop/join，确保在途任务结束前工作表与锁仍有效
        agv::ThreadPool thread_pool_;
        // 放在末尾，避免改变既有成员偏移。0 保留为“无引擎”。
        uint64_t id_ = 0;
        // 析构入口置位；拒绝回调重入时的新提交/新循环。
        std::atomic_bool shutting_down_{false};
    };

}

#endif
