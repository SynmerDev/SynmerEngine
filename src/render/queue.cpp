#include <render/queue.hpp>
#include <logger.hpp>

namespace synmer::render
{

    void CPUCommandQueue::Submit(uint32_t submitCount, const VkSubmitInfo2 *pSubmits, VkFence fence)
    {
        std::shared_ptr<uint32_t> submitCnt = std::make_shared<uint32_t>(submitCount);

        std::lock_guard lock(queueMutex);
        for (int i = 0; i < submitCount; i++)
        {
            const VkSubmitInfo2 &submitInfo = pSubmits[i];

            std::shared_ptr<SubmitInfo> localSubmitInfo = std::make_shared<SubmitInfo>(submitInfo.signalSemaphoreInfoCount,
                                                                                       (std::function<void()> *)(submitInfo.pCommandBufferInfos[0].commandBuffer));

            for (int j = 0; j < submitInfo.signalSemaphoreInfoCount; j++)
                localSubmitInfo->signalSemaphoreInfos[j] = submitInfo.pSignalSemaphoreInfos[j];

            auto callback = [this, localSubmitInfo, fence, submitCnt]()
            {
                (*(localSubmitInfo->callback))();

                for (auto &signalSemInfo : localSubmitInfo->signalSemaphoreInfos)
                {
                    VkSemaphoreSignalInfo signalInfo = {};
                    signalInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO;
                    signalInfo.semaphore = signalSemInfo.semaphore;
                    signalInfo.value = signalSemInfo.value;
                    SYNMER_LOG_DEBUG("submitCnt {} CPU SIGNAL {} {}", (*submitCnt), (void *)(signalSemInfo.semaphore), signalSemInfo.value)
                    SYNMER_VK_CHECK(vkSignalSemaphore(device, &signalInfo),
                                    "Cannot signal CPU queue timeline semaphore")
                }

                if (fence != nullptr && --(*submitCnt) == 0)
                {
                    SYNMER_LOG_DEBUG("SET CPU FENCE OK {}", (void *)fence)
                    ((std::atomic<bool> *)fence)->store(true);
                    ((std::atomic<bool> *)fence)->notify_one();
                }
            };
            std::shared_ptr<uint32_t> counter = std::make_unique<uint32_t>(submitInfo.waitSemaphoreInfoCount);
            for (int j = 0; j < submitInfo.waitSemaphoreInfoCount; j++)
            {
                const VkSemaphoreSubmitInfo &waitInfo = submitInfo.pWaitSemaphoreInfos[j];
                waitInfoMap.try_emplace(waitInfo.semaphore).first->second.emplace(waitInfo.value, counter, callback);
                // 多个等待同一组callback
            }
        }
        idle.store(false);
        idle.notify_one();
        queueCV.notify_one();
    }

    void CPUCommandQueue::process()
    {
        VkSemaphoreWaitInfo semWaitInfo{};
        semWaitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        semWaitInfo.flags = VK_SEMAPHORE_WAIT_ANY_BIT;

        std::vector<VkSemaphore> sems;
        std::vector<uint64_t> vals;
        std::vector<std::function<void()>> callbacks;

        std::unique_lock lock(queueMutex);
        while (running.load())
        {
            bool empty = true;
            for (auto &[semaphore, infoQueue] : waitInfoMap)
            {
                if (infoQueue.size() > 0)
                {
                    empty = false;
                    break;
                }
            }

            if (empty)
            {
                idle.store(true);
                idle.notify_one();
                queueCV.wait(lock);
                continue;
            }
            for (auto &[semaphore, infoQueue] : waitInfoMap)
            {
                for (auto &waitInfo : infoQueue)
                {
                    sems.push_back(semaphore);
                    vals.push_back(waitInfo.value);
                }
            }
            semWaitInfo.semaphoreCount = sems.size();
            semWaitInfo.pSemaphores = sems.data();
            semWaitInfo.pValues = vals.data();
            lock.unlock();

            const VkResult result = vkWaitSemaphores(device, &semWaitInfo, CPU_QUEUE_WAIT_TIMEOUT);
            if (result != VK_TIMEOUT)
            {
                SYNMER_VK_CHECK(result, "Cannot wait for CPU queue timeline semaphores")
                lock.lock();
                for (auto &[semaphore, infoQueue] : waitInfoMap)
                {
                    uint64_t currentVal;
                    SYNMER_VK_CHECK(vkGetSemaphoreCounterValue(device, semaphore, &currentVal),
                                    "Cannot query CPU queue timeline semaphore")
                    auto ub = infoQueue.upper_bound(currentVal);
                    for (auto it = infoQueue.begin(); it != ub; ++it)
                        if (--(*(it->counter)) == 0)
                            callbacks.push_back(it->callback);

                    infoQueue.erase(infoQueue.begin(), ub);
                }
                lock.unlock();

                for (auto &callback : callbacks)
                    callback();
            }

            callbacks.clear();
            sems.clear();
            vals.clear();
            lock.lock();
        }
    }
}