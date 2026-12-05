#include "renderer.hpp"
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <atomic>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace wd {
namespace {
void check(VkResult result,const char* call) {
    if(result!=VK_SUCCESS) throw std::runtime_error(std::string(call)+" failed (Vulkan result "+std::to_string(result)+").");
}
template<class T,class F> std::vector<T> list(F get) {
    std::uint32_t count=0;
    check(get(&count,static_cast<T*>(nullptr)),"Vulkan enumeration");
    std::vector<T> result(count);
    if(count) check(get(&count,result.data()),"Vulkan enumeration");
    result.resize(count);
    return result;
}
struct Image { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; };
struct Buffer { VkBuffer buffer{}; VkDeviceMemory memory{}; void* mapped{}; VkDeviceSize size{}; };
constexpr VkFormat depthFormat=VK_FORMAT_D32_SFLOAT, hdrFormat=VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr std::uint32_t shadowSize=1024;
struct DisplayPush { std::array<float,4> rect, options; };

std::vector<std::uint32_t> shaderCode(std::filesystem::path path) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file) throw std::runtime_error("Could not open shader "+path.string());
    const auto length=file.tellg();
    if(length<20 || length%4!=0) throw std::runtime_error("Invalid shader "+path.string());
    std::vector<std::uint32_t> data(static_cast<std::size_t>(length)/4);
    file.seekg(0); file.read(reinterpret_cast<char*>(data.data()),length);
    return data;
}
VKAPI_ATTR VkBool32 VKAPI_CALL debugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT,
    VkDebugUtilsMessageTypeFlagsEXT,const VkDebugUtilsMessengerCallbackDataEXT* data,void* user) {
    ++*static_cast<std::atomic<unsigned>*>(user);
    std::cerr<<"Vulkan validation: "<<data->pMessage<<'\n';
    return VK_FALSE;
}
bool isSrgb(VkFormat format) { return format==VK_FORMAT_B8G8R8A8_SRGB || format==VK_FORMAT_R8G8B8A8_SRGB; }
}
ImageFile loadAtlas(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    ImageFile i;
    std::string magic;
    int range{};
    if(!(file>>magic>>i.width>>i.height>>range) || (magic!="P5" && magic!="P6") || range!=255 ||
       i.width<1 || i.width>4096 || i.height<1 || i.height>4096 || file.get()!='\n')
        throw std::runtime_error("Invalid bundled image.");
    i.pixels.resize(static_cast<std::size_t>(i.width)*i.height*(magic=="P6" ? 3 : 1));
    if(!file.read(reinterpret_cast<char*>(i.pixels.data()),static_cast<std::streamsize>(i.pixels.size())))
        throw std::runtime_error("The bundled image is incomplete.");
    if(magic=="P6") {
        std::vector<std::uint8_t> rgba(std::size_t(i.width)*i.height*4,255);
        for(std::size_t n=0;n<rgba.size()/4;++n) std::copy_n(i.pixels.data()+n*3,3,rgba.data()+n*4);
        i.pixels=std::move(rgba);
    }
    return i;
}

struct Renderer::Impl {
    GLFWwindow* window{};
    std::filesystem::path assets;
    VkInstance instance{};
    VkDebugUtilsMessengerEXT debug{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice physical{};
    VkDevice device{};
    VkQueue queue{};
    std::uint32_t family{};
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkSemaphore acquire{};
    VkFence fence{};
    VkSwapchainKHR swapchain{};
    VkExtent2D extent{}, desired{};
    VkFormat swapFormat{};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> finals;
    std::vector<VkSemaphore> completed;
    VkFramebuffer shadowFb{}, hdrFb{};
    VkRenderPass shadowPass{}, hdrPass{}, finalPass{};
    VkSampler nearSampler{}, linearSampler{};
    VkDescriptorPool descriptors{};
    VkDescriptorSetLayout sceneSetLayout{}, imageSetLayout{};
    VkDescriptorSet sceneSet{}, hdrSet{}, fontSet{};
    VkPipelineLayout sceneLayout{}, displayLayout{};
    VkPipeline shadowPipe{}, scenePipe{}, postPipe{}, uiPipe{};
    Image shadow, hdr, depth, font, materials;
    Buffer world, ui, uniform, copy;
    std::atomic<unsigned> messages{};
    bool dirty=true, canCapture{};
    unsigned generations{};

    ~Impl();
    void init(bool validation);
    std::uint32_t memoryType(std::uint32_t bits,VkMemoryPropertyFlags flags);
    Image createImage(std::uint32_t w,std::uint32_t h,VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect);
    VkImageView imageView(VkImage image,VkFormat format,VkImageAspectFlags aspect);
    Buffer buffer(VkDeviceSize bytes,VkBufferUsageFlags usage);
    void free(Image& image);
    void free(Buffer& b);
    VkRenderPass pass(VkFormat color,VkImageLayout colorFinal,bool depthAttachment,bool shadowPass);
    VkFramebuffer framebuffer(VkRenderPass pass,std::initializer_list<VkImageView> attachments,VkExtent2D size);
    void descriptorImage(VkDescriptorSet set,std::uint32_t binding,Image image,VkSampler sampler,VkImageLayout layout);
    void upload(Image& target,const char* name,VkFormat format);
    VkPipeline pipeline(const char* vertex,const char* fragment,VkRenderPass pass,VkPipelineLayout layout,
                        bool ui,bool geometry,bool depth,bool depthOnly);
    void recreate();
    void clearSwap();
    void barrier(VkImage i,VkImageAspectFlags aspect,VkImageLayout from,VkImageLayout to,
        VkPipelineStageFlags source,VkPipelineStageFlags target,VkAccessFlags prior,VkAccessFlags next);
    void viewport(Rect r);
    bool draw(const Frame& frame,const std::filesystem::path& screenshot);
};

void Renderer::Impl::init(bool validation) {
    std::vector<const char*> extensions;
    if(window) {
        std::uint32_t count=0;
        const char** required=glfwGetRequiredInstanceExtensions(&count);
        if(!required) throw std::runtime_error("GLFW could not resolve the Vulkan display extensions.");
        extensions.assign(required,required+count);
    } else extensions={VK_KHR_SURFACE_EXTENSION_NAME,VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME};
    if(validation) extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    const VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO,nullptr,"Window Diary",
        VK_MAKE_API_VERSION(0,1,0,0),"Window Diary",VK_MAKE_API_VERSION(0,1,0,0),VK_API_VERSION_1_2};
    const char* layer="VK_LAYER_KHRONOS_validation";
    VkDebugUtilsMessengerCreateInfoEXT messageInfo{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    messageInfo.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    messageInfo.messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT|
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    messageInfo.pfnUserCallback=debugMessage; messageInfo.pUserData=&messages;
    VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    create.pApplicationInfo=&app;
    create.enabledExtensionCount=static_cast<std::uint32_t>(extensions.size()); create.ppEnabledExtensionNames=extensions.data();
    if(validation) { create.enabledLayerCount=1; create.ppEnabledLayerNames=&layer; create.pNext=&messageInfo; }
    check(vkCreateInstance(&create,nullptr,&instance),"Creating the Vulkan instance");
    if(validation) {
        auto start=reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance,"vkCreateDebugUtilsMessengerEXT"));
        if(!start) throw std::runtime_error("Vulkan validation messaging is unavailable.");
        check(start(instance,&messageInfo,nullptr,&debug),"Starting Vulkan validation");
    }
    if(window) check(glfwCreateWindowSurface(instance,window,nullptr,&surface),"Creating the desktop surface");
    else {
        const auto start=reinterpret_cast<PFN_vkCreateHeadlessSurfaceEXT>(vkGetInstanceProcAddr(instance,"vkCreateHeadlessSurfaceEXT"));
        if(!start) throw std::runtime_error("The driver does not support VK_EXT_headless_surface.");
        VkHeadlessSurfaceCreateInfoEXT c{VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
        check(start(instance,&c,nullptr,&surface),"Creating the headless surface");
    }
    int rank=-1;
    for(auto candidate:list<VkPhysicalDevice>([&](auto* n,auto* p){return vkEnumeratePhysicalDevices(instance,n,p);})) {
        VkPhysicalDeviceProperties facts;
        vkGetPhysicalDeviceProperties(candidate,&facts);
        if(facts.apiVersion<VK_API_VERSION_1_2) continue;
        auto available=list<VkExtensionProperties>([&](auto* n,auto* p){return vkEnumerateDeviceExtensionProperties(candidate,nullptr,n,p);});
        if(std::none_of(available.begin(),available.end(),[](const auto& e){return std::strcmp(e.extensionName,VK_KHR_SWAPCHAIN_EXTENSION_NAME)==0;})) continue;
        VkFormatProperties hdrSupport{}, depthSupport{};
        vkGetPhysicalDeviceFormatProperties(candidate,hdrFormat,&hdrSupport);
        vkGetPhysicalDeviceFormatProperties(candidate,depthFormat,&depthSupport);
        constexpr auto hdrFeatures=VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        constexpr auto depthFeatures=VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if((hdrSupport.optimalTilingFeatures&hdrFeatures)!=hdrFeatures ||
           (depthSupport.optimalTilingFeatures&depthFeatures)!=depthFeatures) continue;
        std::uint32_t count=0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate,&count,nullptr);
        std::vector<VkQueueFamilyProperties> properties(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate,&count,properties.data());
        for(std::uint32_t i=0;i<count;++i) {
            VkBool32 present=VK_FALSE;
            if(vkGetPhysicalDeviceSurfaceSupportKHR(candidate,i,surface,&present)!=VK_SUCCESS ||
               !present || !(properties[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)) continue;
            const int score=facts.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 :
                (facts.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1);
            if(score<=rank) break;
            rank=score; physical=candidate; family=i;
            break;
        }
    }
    if(!physical) throw std::runtime_error("No Vulkan 1.2 device can present this game.");
    VkPhysicalDeviceProperties facts;
    vkGetPhysicalDeviceProperties(physical,&facts);
    std::cout<<"Vulkan renderer: "<<facts.deviceName<<'\n';
    const float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex=family; q.queueCount=1; q.pQueuePriorities=&priority;
    const char* swap=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    d.queueCreateInfoCount=1; d.pQueueCreateInfos=&q; d.enabledExtensionCount=1; d.ppEnabledExtensionNames=&swap;
    check(vkCreateDevice(physical,&d,nullptr,&device),"Creating the Vulkan device");
    vkGetDeviceQueue(device,family,0,&queue);
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; pc.queueFamilyIndex=family;
    check(vkCreateCommandPool(device,&pc,nullptr,&pool),"Creating the command pool");
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ca.commandPool=pool; ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; ca.commandBufferCount=1;
    check(vkAllocateCommandBuffers(device,&ca,&cmd),"Allocating commands");
    const VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    const VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,nullptr,VK_FENCE_CREATE_SIGNALED_BIT};
    check(vkCreateSemaphore(device,&sc,nullptr,&acquire),"Creating the acquire semaphore");
    check(vkCreateFence(device,&fc,nullptr,&fence),"Creating the frame fence");
    VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sampler.magFilter=VK_FILTER_NEAREST; sampler.minFilter=VK_FILTER_NEAREST;
    sampler.addressModeU=sampler.addressModeV=sampler.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    check(vkCreateSampler(device,&sampler,nullptr,&nearSampler),"Creating the depth sampler");
    sampler.magFilter=sampler.minFilter=VK_FILTER_LINEAR;
    check(vkCreateSampler(device,&sampler,nullptr,&linearSampler),"Creating the texture sampler");

    const VkDescriptorSetLayoutBinding lights{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,
        VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    const VkDescriptorSetLayoutBinding shadowImage{1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    const VkDescriptorSetLayoutBinding surfaces{2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    const std::array sceneBindings{lights,shadowImage,surfaces};
    VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    sl.bindingCount=static_cast<std::uint32_t>(sceneBindings.size()); sl.pBindings=sceneBindings.data();
    check(vkCreateDescriptorSetLayout(device,&sl,nullptr,&sceneSetLayout),"Creating the scene descriptor layout");
    const VkDescriptorSetLayoutBinding imageBinding{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    sl.bindingCount=1; sl.pBindings=&imageBinding;
    check(vkCreateDescriptorSetLayout(device,&sl,nullptr,&imageSetLayout),"Creating the image descriptor layout");
    const VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,4},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=3; dp.poolSizeCount=2; dp.pPoolSizes=sizes;
    check(vkCreateDescriptorPool(device,&dp,nullptr,&descriptors),"Creating the descriptor pool");
    const VkDescriptorSetLayout layouts[]={sceneSetLayout,imageSetLayout,imageSetLayout};
    VkDescriptorSet sets[3]{};
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool=descriptors; da.descriptorSetCount=3; da.pSetLayouts=layouts;
    check(vkAllocateDescriptorSets(device,&da,sets),"Allocating the descriptor sets");
    sceneSet=sets[0]; hdrSet=sets[1]; fontSet=sets[2];

    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1; pl.pSetLayouts=&sceneSetLayout;
    const VkPushConstantRange lightIndex{VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(int)};
    pl.pushConstantRangeCount=1; pl.pPushConstantRanges=&lightIndex;
    check(vkCreatePipelineLayout(device,&pl,nullptr,&sceneLayout),"Creating the scene pipeline layout");
    const VkPushConstantRange constants{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(DisplayPush)};
    pl.pSetLayouts=&imageSetLayout; pl.pushConstantRangeCount=1; pl.pPushConstantRanges=&constants;
    check(vkCreatePipelineLayout(device,&pl,nullptr,&displayLayout),"Creating the display pipeline layout");
    uniform=buffer(sizeof(LightData),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    const VkDescriptorBufferInfo u{uniform.buffer,0,sizeof(LightData)};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet=sceneSet; write.descriptorCount=1; write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; write.pBufferInfo=&u;
    vkUpdateDescriptorSets(device,1,&write,0,nullptr);

    shadow=createImage(2*shadowSize,shadowSize,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
    shadowPass=pass(VK_FORMAT_UNDEFINED,VK_IMAGE_LAYOUT_UNDEFINED,true,true);
    shadowFb=framebuffer(shadowPass,{shadow.view},{2*shadowSize,shadowSize});
    descriptorImage(sceneSet,1,shadow,nearSampler,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    hdrPass=pass(hdrFormat,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,true,false);
    shadowPipe=pipeline("shadow.vert",nullptr,shadowPass,sceneLayout,false,true,true,true);
    scenePipe=pipeline("scene.vert","scene.frag",hdrPass,sceneLayout,false,true,true,false);
    upload(font,"type.pgm",VK_FORMAT_R8_UNORM);
    upload(materials,"materials.ppm",VK_FORMAT_R8G8B8A8_UNORM);
    descriptorImage(fontSet,0,font,linearSampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    descriptorImage(sceneSet,2,materials,linearSampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    recreate();
}
std::uint32_t Renderer::Impl::memoryType(std::uint32_t bits,VkMemoryPropertyFlags flags) {
    VkPhysicalDeviceMemoryProperties m;
    vkGetPhysicalDeviceMemoryProperties(physical,&m);
    for(std::uint32_t i=0;i<m.memoryTypeCount;++i)
        if((bits&(1u<<i)) && (m.memoryTypes[i].propertyFlags&flags)==flags) return i;
    throw std::runtime_error("The device lacks a required video memory type.");
}
Image Renderer::Impl::createImage(std::uint32_t w,std::uint32_t h,VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect) {
    Image i;
    try {
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType=VK_IMAGE_TYPE_2D; info.format=format; info.extent={w,h,1}; info.mipLevels=1; info.arrayLayers=1;
        info.samples=VK_SAMPLE_COUNT_1_BIT; info.tiling=VK_IMAGE_TILING_OPTIMAL; info.usage=usage;
        check(vkCreateImage(device,&info,nullptr,&i.image),"Creating an image");
        VkMemoryRequirements r;
        vkGetImageMemoryRequirements(device,i.image,&r);
        const VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,nullptr,r.size,memoryType(r.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
        check(vkAllocateMemory(device,&m,nullptr,&i.memory),"Allocating image memory");
        check(vkBindImageMemory(device,i.image,i.memory,0),"Binding image memory");
        i.view=imageView(i.image,format,aspect);
        return i;
    } catch(...) { free(i); throw; }
}
VkImageView Renderer::Impl::imageView(VkImage image,VkFormat format,VkImageAspectFlags aspect) {
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.viewType=VK_IMAGE_VIEW_TYPE_2D; v.image=image; v.format=format; v.subresourceRange={aspect,0,1,0,1};
    VkImageView view;
    check(vkCreateImageView(device,&v,nullptr,&view),"Creating an image view");
    return view;
}
Buffer Renderer::Impl::buffer(VkDeviceSize bytes,VkBufferUsageFlags usage) {
    Buffer b;
    try {
        b.size=bytes;
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size=bytes; info.usage=usage;
        check(vkCreateBuffer(device,&info,nullptr,&b.buffer),"Creating a buffer");
        VkMemoryRequirements r;
        vkGetBufferMemoryRequirements(device,b.buffer,&r);
        constexpr auto flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        const VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,nullptr,r.size,memoryType(r.memoryTypeBits,flags)};
        check(vkAllocateMemory(device,&m,nullptr,&b.memory),"Allocating buffer memory");
        check(vkBindBufferMemory(device,b.buffer,b.memory,0),"Binding buffer memory");
        check(vkMapMemory(device,b.memory,0,bytes,0,&b.mapped),"Mapping frame memory");
        return b;
    } catch(...) { free(b); throw; }
}
void Renderer::Impl::free(Image& i) {
    if(i.view) vkDestroyImageView(device,i.view,nullptr);
    if(i.image) vkDestroyImage(device,i.image,nullptr);
    if(i.memory) vkFreeMemory(device,i.memory,nullptr);
    i={};
}
void Renderer::Impl::free(Buffer& b) {
    if(b.mapped) vkUnmapMemory(device,b.memory);
    if(b.buffer) vkDestroyBuffer(device,b.buffer,nullptr);
    if(b.memory) vkFreeMemory(device,b.memory,nullptr);
    b={};
}
VkRenderPass Renderer::Impl::pass(VkFormat color,VkImageLayout colorFinal,bool withDepth,bool depthOnly) {
    const bool withColor=color!=VK_FORMAT_UNDEFINED;
    std::array<VkAttachmentDescription,2> a{};
    if(withColor) a[0]={0,color,VK_SAMPLE_COUNT_1_BIT,VK_ATTACHMENT_LOAD_OP_CLEAR,VK_ATTACHMENT_STORE_OP_STORE,
        VK_ATTACHMENT_LOAD_OP_DONT_CARE,VK_ATTACHMENT_STORE_OP_DONT_CARE,VK_IMAGE_LAYOUT_UNDEFINED,colorFinal};
    const auto depthIndex=withColor ? 1u : 0u;
    if(withDepth) a[depthIndex]={0,depthFormat,VK_SAMPLE_COUNT_1_BIT,VK_ATTACHMENT_LOAD_OP_CLEAR,
        depthOnly ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE,VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        VK_ATTACHMENT_STORE_OP_DONT_CARE,VK_IMAGE_LAYOUT_UNDEFINED,
        depthOnly ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference cr{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference dr{depthIndex,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
    if(withColor) { sub.colorAttachmentCount=1; sub.pColorAttachments=&cr; }
    if(withDepth) sub.pDepthStencilAttachment=&dr;
    const VkPipelineStageFlags attachStage=(withColor ? VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT : 0)|
        (withDepth ? VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT : 0);
    const VkAccessFlags attachAccess=(withColor ? VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT : 0)|
        (withDepth ? VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT : 0);
    const VkSubpassDependency deps[]={
        {VK_SUBPASS_EXTERNAL,0,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|attachStage,attachStage,
            VK_ACCESS_SHADER_READ_BIT,attachAccess,0},
        {0,VK_SUBPASS_EXTERNAL,attachStage,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,attachAccess,
            VK_ACCESS_SHADER_READ_BIT,0}
    };
    VkRenderPassCreateInfo ci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    ci.attachmentCount=static_cast<unsigned>(withColor)+static_cast<unsigned>(withDepth); ci.pAttachments=a.data();
    ci.subpassCount=1; ci.pSubpasses=&sub;
    if(withDepth) { ci.dependencyCount=2; ci.pDependencies=deps; }
    VkRenderPass result;
    check(vkCreateRenderPass(device,&ci,nullptr,&result),"Creating a render pass");
    return result;
}
VkFramebuffer Renderer::Impl::framebuffer(VkRenderPass renderPass,std::initializer_list<VkImageView> attachments,VkExtent2D size) {
    VkFramebufferCreateInfo ci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    ci.renderPass=renderPass; ci.attachmentCount=static_cast<std::uint32_t>(attachments.size()); ci.pAttachments=attachments.begin();
    ci.width=size.width; ci.height=size.height; ci.layers=1;
    VkFramebuffer fb;
    check(vkCreateFramebuffer(device,&ci,nullptr,&fb),"Creating a framebuffer");
    return fb;
}
void Renderer::Impl::descriptorImage(VkDescriptorSet set,std::uint32_t binding,Image image,VkSampler sampler,VkImageLayout layout) {
    const VkDescriptorImageInfo ii{sampler,image.view,layout};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstSet=set; w.dstBinding=binding; w.descriptorCount=1; w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo=&ii;
    vkUpdateDescriptorSets(device,1,&w,0,nullptr);
}
void Renderer::Impl::barrier(VkImage i,VkImageAspectFlags aspect,VkImageLayout from,VkImageLayout to,
        VkPipelineStageFlags source,VkPipelineStageFlags target,VkAccessFlags prior,VkAccessFlags next) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask=prior; b.dstAccessMask=next; b.oldLayout=from; b.newLayout=to;
    b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED; b.image=i; b.subresourceRange={aspect,0,1,0,1};
    vkCmdPipelineBarrier(cmd,source,target,0,0,nullptr,0,nullptr,1,&b);
}
void Renderer::Impl::upload(Image& target,const char* name,VkFormat format) {
    const auto image=loadAtlas(assets/name);
    const auto w=static_cast<std::uint32_t>(image.width), h=static_cast<std::uint32_t>(image.height);
    target=createImage(w,h,format,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    auto staging=buffer(image.pixels.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    try {
        check(vkResetCommandBuffer(cmd,0),"Resetting texture commands");
        std::memcpy(staging.mapped,image.pixels.data(),image.pixels.size());
        const VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,nullptr,VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        check(vkBeginCommandBuffer(cmd,&begin),"Beginning texture upload");
        barrier(target.image,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy region{};
        region.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; region.imageExtent={w,h,1};
        vkCmdCopyBufferToImage(cmd,staging.buffer,target.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
        barrier(target.image,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
        check(vkEndCommandBuffer(cmd),"Recording texture upload");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount=1; submit.pCommandBuffers=&cmd;
        check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"Uploading the texture");
        check(vkQueueWaitIdle(queue),"Waiting for the texture");
    } catch(...) { free(staging); throw; }
    free(staging);

}
VkPipeline Renderer::Impl::pipeline(const char* vertex,const char* fragment,VkRenderPass renderPass,VkPipelineLayout layout,
    bool forUi,bool geometry,bool useDepth,bool depthOnly) {
    auto module=[&](const char* name) {
        auto code=shaderCode(assets/(std::string(name)+".spv"));
        const VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,nullptr,0,code.size()*4,code.data()};
        VkShaderModule shader{};
        check(vkCreateShaderModule(device,&c,nullptr,&shader),"Loading a shader");
        return shader;
    };
    const auto vs=module(vertex);
    VkShaderModule fs{};
    try {
        if(fragment) fs=module(fragment);
        const VkPipelineShaderStageCreateInfo stages[]={
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,vs,"main",nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,fs,"main",nullptr}};
        const VkVertexInputBindingDescription wb{0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputBindingDescription ub{0,sizeof(UiVertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription wa[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,position)},
            {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,normal)},{2,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,color)},
            {3,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,roughness)},
            {4,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Vertex,u)}};
        const VkVertexInputAttributeDescription ua[]={{0,0,VK_FORMAT_R32G32_SFLOAT,offsetof(UiVertex,x)},
            {1,0,VK_FORMAT_R32G32_SFLOAT,offsetof(UiVertex,u)},{2,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(UiVertex,ink)}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        if(forUi || geometry) {
            input.vertexBindingDescriptionCount=1; input.pVertexBindingDescriptions=forUi ? &ub : &wb;
            input.vertexAttributeDescriptionCount=forUi ? 3 : (depthOnly ? 1 : 5);
            input.pVertexAttributeDescriptions=forUi ? ua : wa;
        }
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount=1; vp.scissorCount=1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode=VK_POLYGON_MODE_FILL; rs.lineWidth=1; rs.cullMode=VK_CULL_MODE_NONE; rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;
        VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        multisample.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable=useDepth; ds.depthWriteEnable=useDepth; ds.depthCompareOp=VK_COMPARE_OP_LESS;
        VkPipelineColorBlendAttachmentState ba{};
        ba.blendEnable=forUi; ba.colorWriteMask=0xf;
        ba.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA; ba.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        ba.colorBlendOp=VK_BLEND_OP_ADD; ba.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
        ba.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; ba.alphaBlendOp=VK_BLEND_OP_ADD;
        VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        if(!depthOnly) { blend.attachmentCount=1; blend.pAttachments=&ba; }
        const VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dy.dynamicStateCount=2; dy.pDynamicStates=states;
        VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        ci.stageCount=fragment ? 2 : 1; ci.pStages=stages; ci.pVertexInputState=&input; ci.pInputAssemblyState=&assembly;
        ci.pViewportState=&vp; ci.pRasterizationState=&rs; ci.pMultisampleState=&multisample; ci.pDepthStencilState=&ds;
        ci.pColorBlendState=&blend; ci.pDynamicState=&dy; ci.renderPass=renderPass; ci.layout=layout;
        VkPipeline p;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&ci,nullptr,&p),"Creating a graphics pipeline");
        vkDestroyShaderModule(device,vs,nullptr);
        if(fs) vkDestroyShaderModule(device,fs,nullptr);
        return p;
    } catch(...) {
        vkDestroyShaderModule(device,vs,nullptr);
        if(fs) vkDestroyShaderModule(device,fs,nullptr);
        throw;
    }
}
void Renderer::Impl::clearSwap() {
    for(auto f:finals) vkDestroyFramebuffer(device,f,nullptr);
    for(auto v:views) vkDestroyImageView(device,v,nullptr);
    for(auto s:completed) vkDestroySemaphore(device,s,nullptr);
    finals.clear(); views.clear(); images.clear(); completed.clear();
    if(hdrFb) vkDestroyFramebuffer(device,hdrFb,nullptr);
    hdrFb={};
    free(hdr); free(depth); free(copy);
}
void Renderer::Impl::recreate() {
    if(!desired.width || !desired.height) return;
    check(vkDeviceWaitIdle(device),"Waiting for resize");
    VkSurfaceCapabilitiesKHR caps;
    check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps),"Reading surface capabilities");
    if(caps.currentExtent.width!=UINT32_MAX && (!caps.currentExtent.width || !caps.currentExtent.height)) return;
    const auto formats=list<VkSurfaceFormatKHR>([&](auto* n,auto* p){return vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,n,p);});
    if(formats.empty()) throw std::runtime_error("The surface has no color formats.");
    auto selected=formats.front();
    if(selected.format==VK_FORMAT_UNDEFINED) selected.format=VK_FORMAT_B8G8R8A8_SRGB;
    else for(auto format:formats) if(isSrgb(format.format) && format.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
        selected=format; break;
    }
    const VkExtent2D newExtent=caps.currentExtent.width!=UINT32_MAX ? caps.currentExtent : VkExtent2D{
        std::clamp(desired.width,caps.minImageExtent.width,caps.maxImageExtent.width),
        std::clamp(desired.height,caps.minImageExtent.height,caps.maxImageExtent.height)};
    const bool supported=(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)!=0;
    const bool rgb=selected.format==VK_FORMAT_B8G8R8A8_SRGB || selected.format==VK_FORMAT_R8G8B8A8_SRGB ||
        selected.format==VK_FORMAT_B8G8R8A8_UNORM || selected.format==VK_FORMAT_R8G8B8A8_UNORM;
    canCapture=supported && rgb;
    const auto mode=static_cast<VkCompositeAlphaFlagBitsKHR>(caps.supportedCompositeAlpha&(~caps.supportedCompositeAlpha+1));
    const auto imageCount=caps.maxImageCount ? std::min(caps.minImageCount+1,caps.maxImageCount) : caps.minImageCount+1;
    VkSwapchainCreateInfoKHR c{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    c.surface=surface; c.minImageCount=imageCount; c.imageFormat=selected.format; c.imageColorSpace=selected.colorSpace;
    c.imageExtent=newExtent; c.imageArrayLayers=1;
    c.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|(canCapture ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
    c.preTransform=caps.currentTransform; c.compositeAlpha=mode; c.presentMode=VK_PRESENT_MODE_FIFO_KHR;
    c.clipped=VK_TRUE; c.oldSwapchain=swapchain;
    VkSwapchainKHR next{};
    check(vkCreateSwapchainKHR(device,&c,nullptr,&next),"Creating the swapchain");
    clearSwap();
    if(swapchain) vkDestroySwapchainKHR(device,swapchain,nullptr);
    swapchain=next;
    extent=newExtent;
    if(selected.format!=swapFormat) {
        if(postPipe) vkDestroyPipeline(device,postPipe,nullptr);
        if(uiPipe) vkDestroyPipeline(device,uiPipe,nullptr);
        if(finalPass) vkDestroyRenderPass(device,finalPass,nullptr);
        postPipe={}; uiPipe={}; finalPass={};
        swapFormat=selected.format;
        finalPass=pass(swapFormat,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,false,false);
        postPipe=pipeline("post.vert","post.frag",finalPass,displayLayout,false,false,false,false);
        uiPipe=pipeline("ui.vert","ui.frag",finalPass,displayLayout,true,false,false,false);
    }
    images=list<VkImage>([&](auto* n,auto* p){return vkGetSwapchainImagesKHR(device,swapchain,n,p);});
    for(auto i:images) {
        views.push_back(imageView(i,swapFormat,VK_IMAGE_ASPECT_COLOR_BIT));
        finals.push_back(framebuffer(finalPass,{views.back()},extent));
        VkSemaphore s{};
        const VkSemaphoreCreateInfo info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        check(vkCreateSemaphore(device,&info,nullptr,&s),"Creating the present semaphore");
        completed.push_back(s);
    }
    hdr=createImage(extent.width,extent.height,hdrFormat,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    depth=createImage(extent.width,extent.height,depthFormat,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
    hdrFb=framebuffer(hdrPass,{hdr.view,depth.view},extent);
    descriptorImage(hdrSet,0,hdr,linearSampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    ++generations; dirty=false;
}
void Renderer::Impl::viewport(Rect r) {
    const VkViewport vp{r.x,r.y,r.w,r.h,0,1};
    const VkRect2D box{{static_cast<int>(r.x),static_cast<int>(r.y)},
        {static_cast<std::uint32_t>(r.w),static_cast<std::uint32_t>(r.h)}};
    vkCmdSetViewport(cmd,0,1,&vp); vkCmdSetScissor(cmd,0,1,&box);
}
bool Renderer::Impl::draw(const Frame& f,const std::filesystem::path& screenshot) {
    if(!desired.width || !desired.height || !f.viewport.w || !f.viewport.h) return false;
    if(dirty) {
        const auto previous=extent;
        recreate();
        if(dirty || previous.width!=extent.width || previous.height!=extent.height) return false;
    }
    if(!swapchain) return false;
    const bool capture=!screenshot.empty();
    if(capture && !canCapture) throw std::runtime_error("This display cannot copy rendered images.");
    check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"Waiting for the previous frame");
    std::uint32_t i{};
    const auto got=vkAcquireNextImageKHR(device,swapchain,250000000,acquire,VK_NULL_HANDLE,&i);
    if(got==VK_TIMEOUT || got==VK_NOT_READY) return false;
    if(got==VK_ERROR_OUT_OF_DATE_KHR) { dirty=true; return false; }
    if(got!=VK_SUBOPTIMAL_KHR) check(got,"Acquiring the frame");
    check(vkResetFences(device,1,&fence),"Resetting the frame fence");
    check(vkResetCommandBuffer(cmd,0),"Resetting commands");
    auto transfer=[&](Buffer& target,const auto& vertices) {
        const auto bytes=vertices.size()*sizeof(vertices[0]);
        if(!bytes) return;
        if(target.size<bytes) {
            free(target); target=buffer(std::max<std::size_t>(bytes*2,256*1024),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }
        std::memcpy(target.mapped,vertices.data(),bytes);
    };
    transfer(world,f.world); transfer(ui,f.ui);
    std::memcpy(uniform.mapped,&f.light,sizeof(LightData));
    if(capture && !copy.buffer) copy=buffer(static_cast<VkDeviceSize>(extent.width)*extent.height*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    const VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,nullptr,VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    check(vkBeginCommandBuffer(cmd,&begin),"Beginning the frame");
    const VkDeviceSize offset=0;
    const VkClearValue depthClear{.depthStencil={1,0}};
    const VkClearValue colorClear{.color={{.018f,.027f,.024f,0.f}}};
    auto open=[&](VkRenderPass pass,VkFramebuffer fb,VkExtent2D e,const VkClearValue* values,std::uint32_t count) {
        const VkRenderPassBeginInfo ri{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,nullptr,pass,fb,{{0,0},e},count,values};
        vkCmdBeginRenderPass(cmd,&ri,VK_SUBPASS_CONTENTS_INLINE);
    };
    auto drawWorld=[&](VkPipeline p) {
        if(f.world.empty()) return;
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,p);
        vkCmdBindVertexBuffers(cmd,0,1,&world.buffer,&offset);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,sceneLayout,0,1,&sceneSet,0,nullptr);
        const auto first=p==shadowPipe ? f.nonShadowVertices : 0u;
        vkCmdDraw(cmd,static_cast<std::uint32_t>(f.world.size())-first,1,first,0);
    };
    open(shadowPass,shadowFb,{2*shadowSize,shadowSize},&depthClear,1);
    for(int light=0;light<(f.light.lamp[3]>0 ? 2 : 1);++light) {
        float tile=static_cast<float>(shadowSize);
        viewport({light*tile,0,tile,tile});
        vkCmdPushConstants(cmd,sceneLayout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(light),&light);
        drawWorld(shadowPipe);
    }
    vkCmdEndRenderPass(cmd);
    const VkClearValue clears[]={colorClear,depthClear};
    open(hdrPass,hdrFb,extent,clears,2);
    auto scene=f.viewport;
    scene.x=std::clamp(scene.x,0.f,static_cast<float>(extent.width-1));
    scene.y=std::clamp(scene.y,0.f,static_cast<float>(extent.height-1));
    scene.w=std::clamp(scene.w,1.f,extent.width-scene.x);
    scene.h=std::clamp(scene.h,1.f,extent.height-scene.y);
    viewport(scene);
    drawWorld(scenePipe);
    vkCmdEndRenderPass(cmd);
    open(finalPass,finals[i],extent,&colorClear,1);
    const float w=static_cast<float>(extent.width),h=static_cast<float>(extent.height);
    viewport({0,0,w,h});
    const float convert=isSrgb(swapFormat) ? 0.f : 1.f;
    const auto flags=VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT;
    const DisplayPush post{{scene.x/w,scene.y/h,scene.w/w,scene.h/h},{1.05f,convert,f.transition,f.fovScale}};
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,postPipe);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,displayLayout,0,1,&hdrSet,0,nullptr);
    vkCmdPushConstants(cmd,displayLayout,flags,0,sizeof(post),&post);
    vkCmdDraw(cmd,3,1,0,0);
    if(!f.ui.empty()) {
        const DisplayPush ink{{0,0,w,h},{1,convert,0,0}};
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,uiPipe);
        vkCmdBindVertexBuffers(cmd,0,1,&ui.buffer,&offset);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,displayLayout,0,1,&fontSet,0,nullptr);
        vkCmdPushConstants(cmd,displayLayout,flags,0,sizeof(ink),&ink);
        vkCmdDraw(cmd,static_cast<std::uint32_t>(f.ui.size()),1,0,0);
    }
    vkCmdEndRenderPass(cmd);
    if(capture) {
        barrier(images[i],VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
        VkBufferImageCopy region{};
        region.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; region.imageExtent={extent.width,extent.height,1};
        vkCmdCopyImageToBuffer(cmd,images[i],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,copy.buffer,1,&region);
        barrier(images[i],VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,VK_ACCESS_TRANSFER_READ_BIT,0);
    } else barrier(images[i],VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,0);
    check(vkEndCommandBuffer(cmd),"Recording the frame");
    constexpr VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    const VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO,nullptr,1,&acquire,&wait,1,&cmd,1,&completed[i]};
    check(vkQueueSubmit(queue,1,&submit,fence),"Submitting the frame");
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount=1; present.pWaitSemaphores=&completed[i]; present.swapchainCount=1;
    present.pSwapchains=&swapchain; present.pImageIndices=&i;
    const auto done=vkQueuePresentKHR(queue,&present);
    if(done==VK_ERROR_OUT_OF_DATE_KHR || done==VK_SUBOPTIMAL_KHR || got==VK_SUBOPTIMAL_KHR) dirty=true;
    else check(done,"Presenting the frame");
    if(capture) {
        check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"Waiting for the screenshot");
        const bool bgra=swapFormat==VK_FORMAT_B8G8R8A8_SRGB || swapFormat==VK_FORMAT_B8G8R8A8_UNORM;
        const auto* pixels=static_cast<const char*>(copy.mapped);
        std::ofstream out(screenshot,std::ios::binary);
        out<<"P6\n"<<extent.width<<' '<<extent.height<<"\n255\n";
        std::vector<char> row(static_cast<std::size_t>(extent.width)*3);
        for(unsigned y=0;y<extent.height;++y) {
            for(unsigned x=0;x<extent.width;++x) {
                const auto p=pixels+(static_cast<std::size_t>(y)*extent.width+x)*4;
                row[x*3]=p[bgra ? 2 : 0]; row[x*3+1]=p[1]; row[x*3+2]=p[bgra ? 0 : 2];
            }
            out.write(row.data(),static_cast<std::streamsize>(row.size()));
        }
        out.close();
        if(!out) throw std::runtime_error("Could not write the screenshot.");
    }
    return true;
}
Renderer::Impl::~Impl() {
    if(device) {
        vkDeviceWaitIdle(device);
        clearSwap();
        if(swapchain) vkDestroySwapchainKHR(device,swapchain,nullptr);
        if(shadowFb) vkDestroyFramebuffer(device,shadowFb,nullptr);
        for(auto p:{shadowPipe,scenePipe,postPipe,uiPipe}) if(p) vkDestroyPipeline(device,p,nullptr);
        for(auto p:{shadowPass,hdrPass,finalPass}) if(p) vkDestroyRenderPass(device,p,nullptr);
        for(auto p:{sceneLayout,displayLayout}) if(p) vkDestroyPipelineLayout(device,p,nullptr);
        if(descriptors) vkDestroyDescriptorPool(device,descriptors,nullptr);
        for(auto l:{sceneSetLayout,imageSetLayout}) if(l) vkDestroyDescriptorSetLayout(device,l,nullptr);
        for(auto s:{nearSampler,linearSampler}) if(s) vkDestroySampler(device,s,nullptr);
        free(shadow); free(font); free(materials); free(world); free(ui); free(uniform);
        if(fence) vkDestroyFence(device,fence,nullptr);
        if(acquire) vkDestroySemaphore(device,acquire,nullptr);
        if(pool) vkDestroyCommandPool(device,pool,nullptr);
        vkDestroyDevice(device,nullptr);
    }
    if(surface) vkDestroySurfaceKHR(instance,surface,nullptr);
    if(debug) {
        const auto stop=reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance,"vkDestroyDebugUtilsMessengerEXT"));
        if(stop) stop(instance,debug,nullptr);
    }
    if(instance) vkDestroyInstance(instance,nullptr);
}
Renderer::Renderer(GLFWwindow* window,const std::filesystem::path& assets,bool validation,int width,int height)
    : p_(std::make_unique<Impl>()) {
    p_->window=window; p_->assets=assets;
    p_->desired={static_cast<std::uint32_t>(std::max(0,width)),static_cast<std::uint32_t>(std::max(0,height))};
    p_->init(validation);
}
Renderer::~Renderer()=default;
void Renderer::resize(int w,int h) {
    const VkExtent2D n{static_cast<std::uint32_t>(std::max(0,w)),static_cast<std::uint32_t>(std::max(0,h))};
    if(n.width!=p_->desired.width || n.height!=p_->desired.height) {p_->desired=n; p_->dirty=true;}
}
bool Renderer::draw(const Frame& f,const std::filesystem::path& screenshot) { return p_->draw(f,screenshot); }
int Renderer::width() const { return static_cast<int>(p_->extent.width); }
int Renderer::height() const { return static_cast<int>(p_->extent.height); }
unsigned Renderer::recreations() const { return p_->generations; }
unsigned Renderer::validationMessages() const { return p_->messages; }
}
