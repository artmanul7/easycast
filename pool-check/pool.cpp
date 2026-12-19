// SPDX-License-Identifier: GPL-2.0-or-later
// Local diagnostic for the texture CommandPool change. No game files required.
// Run prepare.py first. The class body and member functions come from the patch under test.
#define NOMINMAX
#include <vulkan/vulkan.hpp>
#include <chrono>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <string>
#include <atomic>
#include <stdexcept>
#include <memory>

#define WARN_LOG(...) throw std::runtime_error("fence wait failed")
struct Deletable { virtual ~Deletable() = default; };
struct FlightManager { virtual void addToFlight(Deletable*) = 0; virtual ~FlightManager() = default; };
struct VulkanContext {
    vk::Device device;
    vk::Queue q;
    uint32_t family;
    static VulkanContext* Instance() { static VulkanContext c; return &c; }
    vk::Device GetDevice() { return device; }
    uint32_t GetGraphicsQueueFamilyIndex() { return family; }
    void SubmitCommandBuffers(const std::vector<vk::CommandBuffer>& cmds, vk::Fence f) {
        vk::SubmitInfo s;
        s.setCommandBuffers(cmds);
        q.submit(s, f);
    }
};
#include "pool_impl.inc"

static std::atomic<int> errors{};
static VKAPI_ATTR VkBool32 VKAPI_CALL onError(VkDebugUtilsMessageSeverityFlagBitsEXT, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT *data, void*) {
    ++errors;
    if (errors<6) fprintf(stderr,"%s\n",data->pMessage);
    return VK_FALSE;
}
using Clock = std::chrono::steady_clock;
void exercise(vk::PhysicalDevice gpu, bool validate, int length) {
    auto fams=gpu.getQueueFamilyProperties();
    uint32_t family=0;
    while (family<fams.size() && !(fams[family].queueFlags & vk::QueueFlagBits::eGraphics)) ++family;
    if (family==fams.size()) throw std::runtime_error("No graphics queue");
    const float priority=1;
    vk::DeviceQueueCreateInfo qci({},family,1,&priority);
    auto dev=gpu.createDeviceUnique(vk::DeviceCreateInfo({},1,&qci));
    auto& ctx=*VulkanContext::Instance();
    ctx.device=*dev; ctx.q=dev->getQueue(family,0); ctx.family=family;
    printf("%s validation=%d\n",gpu.getProperties().deviceName.data(),validate);
    constexpr int words=1024, bytes=words*sizeof(uint32_t);
    vk::UniqueDeviceMemory memory[2];
    vk::UniqueBuffer buf[2];
    uint32_t* mapped[2];
    auto props=gpu.getMemoryProperties();
    const auto flags=vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
    for (int i=0;i<2;++i) {
        buf[i]=dev->createBufferUnique(vk::BufferCreateInfo({},bytes,vk::BufferUsageFlagBits::eTransferDst));
        auto req=dev->getBufferMemoryRequirements(*buf[i]);
        uint32_t k=0;
        for (;k<props.memoryTypeCount;++k)
            if ((req.memoryTypeBits&(1u<<k)) && (props.memoryTypes[k].propertyFlags&flags)==flags) break;
        if (k==props.memoryTypeCount) throw std::runtime_error("No coherent heap");
        memory[i]=dev->allocateMemoryUnique(vk::MemoryAllocateInfo(req.size,k));
        dev->bindBufferMemory(*buf[i],*memory[i],0);
        mapped[i]=(uint32_t*)dev->mapMemory(*memory[i],0,bytes);
    }
    CommandPool pool;
    for (char mode:std::string("ABBA")) {
        bool valid[2]={};
        uint32_t expected[2]={};
        pool.Init(2);
        auto verify=[&](int i) {
            if (!valid[i]) return;
            for (int j=0;j<words;++j)
                if (mapped[i][j]!=expected[i]+j) throw std::runtime_error("Data mismatch");
            valid[i]=false;
        };
        std::vector<double> times;
        times.reserve(length);
        auto start=Clock::now();
        for(int frame=0;frame<length+100;++frame) {
            if(frame==100) start=Clock::now();
            auto t=Clock::now();
            if(mode=='A') pool.BeginFrame(); else pool.BeginFrame({});
            auto dt=std::chrono::duration<double,std::micro>(Clock::now()-t).count();
            if (frame>=100) times.push_back(dt);
            int i=pool.GetIndex();
            verify(i);
            if (validate && frame%43==0) { pool.abortFrame(); continue; }
            uint32_t data[words];
            expected[i]=frame*words;
            for(int j=0;j<words;++j) data[j]=expected[i]+j;
            auto cmd=pool.Allocate();
            cmd.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
            for (int j=0;j<words;j+=16)
                vkCmdUpdateBuffer(cmd,*buf[i],j*4,64,data+j);
            vk::MemoryBarrier mb(vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eHostRead);
            cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,vk::PipelineStageFlagBits::eHost,{},mb,{},{});
            cmd.end();
            valid[i]=true;
            if (validate && frame%13==0) {pool.EndFrameAndWait();verify(i);}
            else pool.EndFrame();
        }
        pool.Term();
        double elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        verify(0);verify(1);
        std::sort(times.begin(),times.end());
        printf("%c samples=%d median_us=%.3f p99_us=%.3f loop_us=%.3f\n",mode,length,times[length/2],times[length*99/100],elapsed/length);
    }
    for(int i=0;i<2;i++) dev->unmapMemory(*memory[i]);
}
int main(int argc,char** argv) try {
    bool check=argc==1;
    const char* layer="VK_LAYER_KHRONOS_validation";
    const char* ext=VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    vk::ApplicationInfo app("pool-check",1,nullptr,0,VK_API_VERSION_1_1);
    auto inst=vk::createInstanceUnique(vk::InstanceCreateInfo({},&app,check,&layer,check,&ext));
    VkDebugUtilsMessengerEXT messenger{};
    if (check) {
        VkDebugUtilsMessengerCreateInfoEXT m{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        m.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        m.messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        m.pfnUserCallback=onError;
        auto create=(PFN_vkCreateDebugUtilsMessengerEXT)inst->getProcAddr("vkCreateDebugUtilsMessengerEXT");
        if(!create || create(*inst,&m,nullptr,&messenger)!=VK_SUCCESS) return 3;
    }
    auto devices=inst->enumeratePhysicalDevices();
    for(auto g:devices) exercise(g,check,check?400:2500);
    if(check) ((PFN_vkDestroyDebugUtilsMessengerEXT)inst->getProcAddr("vkDestroyDebugUtilsMessengerEXT"))(*inst,messenger,nullptr);
    printf("devices=%zu issues=%d\n",devices.size(),errors.load());
    return errors||devices.empty();
} catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 2;}
