/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: thread_pool.h  
 *  Copyright (c) 2024-2024 scofieldzhu
 *  
 *  MIT License
 *  
 *  Permission is hereby granted, free of charge, to any person obtaining a copy
 *  of this software and associated documentation files (the "Software"), to deal
 *  in the Software without restriction, including without limitation the rights
 *  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *  copies of the Software, and to permit persons to whom the Software is
 *  furnished to do so, subject to the following conditions:
 *  
 *  The above copyright notice and this permission notice shall be included in all
 *  copies or substantial portions of the Software.
 *  
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *  SOFTWARE.
 */

#ifndef __agile_vision_basic_thread_pool_h__
#define __agile_vision_basic_thread_pool_h__

#include <atomic>
#include <condition_variable>
#include <functional>
#include <thread>
#include <mutex>
#include <queue>
#include "agile_vision/basic/basic_export.h"

namespace agv {

    class AGV_BASIC_API ThreadPool
    {
    public:
        using task_func = std::function<void()>;
        /// @brief 入队；池正在停止时返回 false 并丢弃任务。
        bool tryEnqueue(task_func&& t);
        void enqueue(task_func&& t);
        /// @brief 停止并等待工作线程退出，丢弃尚未开始的任务；可重复调用。
        void shutdown();
        /// @brief 当前线程是否为本池的工作线程（用于避免同池等待造成线程饥饿）。
        bool isWorkerThread()const;
        explicit ThreadPool(size_t number);
        ~ThreadPool();

    private:
        std::queue<task_func> pending_tasks_;
        std::vector<std::thread> workers_;
        std::condition_variable cv_;
        std::mutex mutex_;
        std::atomic<bool> stop_{false};
    };

}

#endif