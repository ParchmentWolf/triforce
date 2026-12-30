// ((Triforce) char_dye.h's Rainbow) A part texture whose dye has a colour that runs through the hues: dyed on the GPU (shaders/char_dye.comp),
// once a frame, into an image of its own that his draws take instead of the copy dyed on the CPU (vk_draw.cpp dye_swap). That copy is drawn
// until the image is there, and always where the GPU cannot. In vk_texture.cpp, its recording and its lock the textures'
/// What the last sampled view on this thread came to (texture_view): the same is made of the running image
struct ViewAsked {
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageViewType type = VK_IMAGE_VIEW_TYPE_2D;
    uint32_t level0 = 0, levels = 0, layer0 = 0;
    VkComponentMapping channels{};
    bool operator==(const ViewAsked& o) const {
        return format == o.format && type == o.type && level0 == o.level0 && levels == o.levels && layer0 == o.layer0 && channels.r == o.channels.r &&
               channels.g == o.channels.g && channels.b == o.channels.b && channels.a == o.channels.a;
    }
};
thread_local ViewAsked view_asked;
namespace dye_live {
struct Live {
    Texture* from;
    VkImage from_image;                    // (made anew: this one too)
    uint32_t entry, levels, w, h;
    VkImageView in = VK_NULL_HANDLE;       // (the texture as the game has it)
    std::vector<std::pair<ViewAsked, VkImageView>> out;   // (what his draws sample: the levels and the channels each view of theirs asks for)
    VkImage image = VK_NULL_HANDLE;
    VmaAllocation allocation = nullptr;
    std::vector<VkImageView> level;        // (each, to write)
    VkBuffer parts = VK_NULL_HANDLE;       // (its dye's parts as the shader reads them, written before each time)
    VmaAllocation parts_allocation = nullptr;
    uint64_t bytes = 0;
    bool srgb = false, painted = false;
    uint64_t drawn = 0;                    // (the frame a draw last took it: texture_dye_live. Painted only while drawn, let go after kIdle)
};
struct Want { Texture* from; uint32_t entry; VkFormat format; };
constexpr uint64_t kIdle = 600;   // (frames not drawn before its image is let go: about 10 s)
std::vector<Live> lives;
std::vector<Want> wants;
std::vector<std::pair<uint32_t, uint32_t>> refused;   // (a texture's id and the dye that could not be made for it)
VkPipelineLayout layout = VK_NULL_HANDLE;
VkPipeline pipeline = VK_NULL_HANDLE;
VkSampler sampler = VK_NULL_HANDLE;
struct Push { int32_t level, count, linear_source, keep; };
constexpr int kParts = 12;
struct PartGpu { uint32_t q[4]; int32_t areas[4]; float area[4][4]; };   // (char_dye.comp Part)
static_assert(sizeof(PartGpu) == 96);

bool ready() {
    static int state = 0;
    if (state) return state > 0;
    state = -1;
    if (!dev.push_descriptor || !vkCmdPushDescriptorSetKHR || getenv("RX_VK_DYE_CPU")) return false;
    const VkDescriptorSetLayoutBinding b[3] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
                                               {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
                                               {2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    sl.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR, sl.bindingCount = 3, sl.pBindings = b;
    VkDescriptorSetLayout set = VK_NULL_HANDLE;
    if (vkCreateDescriptorSetLayout(dev.device, &sl, nullptr, &set) != VK_SUCCESS) return false;
    const VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1, pl.pSetLayouts = &set, pl.pushConstantRangeCount = 1, pl.pPushConstantRanges = &range;
    const VkResult lr = vkCreatePipelineLayout(dev.device, &pl, nullptr, &layout);
    vkDestroyDescriptorSetLayout(dev.device, set, nullptr);
    if (lr != VK_SUCCESS) return false;
    VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    mi.codeSize = sizeof CHAR_DYE_COMP_SPV, mi.pCode = CHAR_DYE_COMP_SPV;
    VkShaderModule m = VK_NULL_HANDLE;
    if (vkCreateShaderModule(dev.device, &mi, nullptr, &m) != VK_SUCCESS) return false;
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT, ci.stage.module = m, ci.stage.pName = "main", ci.layout = layout;
    const VkResult pr = texture_compute_pipeline(ci, &pipeline);
    vkDestroyShaderModule(dev.device, m, nullptr);
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = si.minFilter = VK_FILTER_NEAREST, si.maxLod = VK_LOD_CLAMP_NONE;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (pr != VK_SUCCESS || vkCreateSampler(dev.device, &si, nullptr, &sampler) != VK_SUCCESS) {
        logf("vk: the Rainbow colours' dye could not be made on this GPU: they stay still");
        return false;
    }
    state = 1;
    return true;
}
void let_go(Live& l, uint64_t value) {
    Dead d{value, l.image, l.allocation, std::move(l.level), {}};
    if (l.in) d.views.push_back(l.in);
    d.buffer = l.parts, d.buffer_alloc = l.parts_allocation;
    for (const auto& o : l.out) d.views.push_back(o.second);
    dead.push_back(std::move(d));
    total_bytes -= std::min(total_bytes, l.bytes);
}
/// A texture goes: what is dyed from it too (destroy_later)
void gone(Texture& tex) {
    std::erase_if(wants, [&](const Want& w) { return w.from == &tex; });
    std::erase_if(lives, [&](Live& l) {
        if (l.from != &tex) return false;
        let_go(l, std::max(tex.last_value, rec_value));
        return true;
    });
}
VkImageView view_of(VkImage image, VkFormat f, VkImageViewType type, uint32_t level, uint32_t n, const VkComponentMapping& channels, VkImageUsageFlags use) {
    VkImageViewUsageCreateInfo uc{VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO};
    uc.usage = use;
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.pNext = &uc, vi.image = image, vi.viewType = type, vi.format = f, vi.components = channels;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, n, 0, 1};
    VkImageView v = VK_NULL_HANDLE;
    return vkCreateImageView(dev.device, &vi, nullptr, &v) == VK_SUCCESS ? v : VK_NULL_HANDLE;
}
/// The running image viewed as a draw asks for the texture (its sRGB, its levels, its channels)
VkImageView seen_as(Live& l, const ViewAsked& a) {
    for (const auto& o : l.out) if (o.first == a) return o.second;
    if (a.layer0 || a.level0 >= l.levels || !a.levels || a.levels > l.levels - a.level0) return VK_NULL_HANDLE;
    const VkImageView v = view_of(l.image, linear_twin(a.format) != a.format ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM, a.type, a.level0, a.levels, a.channels,
                                  VK_IMAGE_USAGE_SAMPLED_BIT);
    if (v) l.out.push_back({a, v});
    return v;
}
bool make(const Want& w) {
    Texture& t = *w.from;
    Live l{&t, t.image, w.entry, t.levels, t.width, t.height};
    l.srgb = linear_twin(w.format) != w.format;
    l.in = make_view(&t, VK_IMAGE_VIEW_TYPE_2D, w.format, VK_IMAGE_ASPECT_COLOR_BIT, 0, t.levels, 0, 1, {}, VK_IMAGE_USAGE_SAMPLED_BIT);
    if (!l.in) return false;
    const VkFormat formats[2] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB};
    VkImageFormatListCreateInfo fl{VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO};
    fl.viewFormatCount = 2, fl.pViewFormats = formats;
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.pNext = &fl;
    ii.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT | VK_IMAGE_CREATE_EXTENDED_USAGE_BIT;
    ii.imageType = VK_IMAGE_TYPE_2D, ii.format = formats[0], ii.extent = {t.width, t.height, 1};
    ii.mipLevels = t.levels, ii.arrayLayers = 1, ii.samples = VK_SAMPLE_COUNT_1_BIT, ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (!create_image(ii, l.image, l.allocation)) {
        vkDestroyImageView(dev.device, l.in, nullptr);
        return false;
    }
    for (uint32_t i = 0; i < t.levels; i++)
        if (const VkImageView v = view_of(l.image, formats[0], VK_IMAGE_VIEW_TYPE_2D, i, 1, {}, VK_IMAGE_USAGE_STORAGE_BIT)) l.level.push_back(v);
    if (l.level.size() != t.levels || !create_buffer(sizeof(PartGpu) * kParts, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, l.parts, l.parts_allocation, nullptr)) {
        for (const VkImageView v : l.level) vkDestroyImageView(dev.device, v, nullptr);
        vkDestroyImageView(dev.device, l.in, nullptr);
        destroy_image(l.image, l.allocation);
        return false;
    }
    l.bytes = allocation_size(l.allocation), total_bytes += l.bytes;
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    b.dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, b.dstAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = l.image, b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, t.levels, 0, 1};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    di.imageMemoryBarrierCount = 1, di.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(upload_cmd(), &di);
    logf("vk: the Rainbow colours: texture %#llx (%ux%u, %u levels, vk %d) is dyed %u on the GPU each frame", (unsigned long long)t.gpu, l.w, l.h, l.levels,
         (int)w.format, w.entry);
    l.drawn = frame_no;
    lives.push_back(std::move(l));
    return true;
}
void paint(VkCommandBuffer cmd, Live& l, const std::vector<char_dye::Part>& parts) {
    Push pc{};
    PartGpu told[kParts]{};
    pc.linear_source = l.srgb;
    for (const char_dye::Part& p : parts) {
        if (pc.count == kParts) break;
        float lin[3] = {p.lin[0], p.lin[1], p.lin[2]};
        if (p.speed) char_dye::rainbow(p, lin);
        const float k = char_dye::carry_of(p, lin);
        PartGpu& g = told[pc.count];
        const auto two = [](float a, float b) { return (uint32_t)char_dye::half(a) | (uint32_t)char_dye::half(b) << 16; };
        g.q[0] = two(lin[0] * k, lin[1] * k), g.q[1] = two(lin[2] * k, p.hue_lo), g.q[2] = two(p.hue_hi, p.min_sat), g.q[3] = two(p.min_val, p.max_val);
        g.areas[0] = p.nrects;
        std::memcpy(g.area, p.rects, sizeof(float) * 4 * (size_t)p.nrects);
        if (p.keep) pc.keep |= 1 << pc.count;
        pc.count++;
    }
    vkCmdUpdateBuffer(cmd, l.parts, 0, sizeof told, told);
    VkMemoryBarrier2 mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    mb.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT, mb.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    mb.dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, mb.dstAccessMask = VK_ACCESS_2_UNIFORM_READ_BIT;
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    di.memoryBarrierCount = 1, di.pMemoryBarriers = &mb;
    vkCmdPipelineBarrier2(cmd, &di);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    for (uint32_t i = 0; i < l.levels; i++) {
        const VkDescriptorImageInfo in{sampler, l.in, VK_IMAGE_LAYOUT_GENERAL}, out{VK_NULL_HANDLE, l.level[i], VK_IMAGE_LAYOUT_GENERAL};
        const VkDescriptorBufferInfo said{l.parts, 0, VK_WHOLE_SIZE};
        VkWriteDescriptorSet wr[3]{{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}, {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}, {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
        wr[0].dstBinding = 0, wr[0].descriptorCount = 1, wr[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, wr[0].pImageInfo = &in;
        wr[1].dstBinding = 1, wr[1].descriptorCount = 1, wr[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, wr[1].pImageInfo = &out;
        wr[2].dstBinding = 2, wr[2].descriptorCount = 1, wr[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, wr[2].pBufferInfo = &said;
        vkCmdPushDescriptorSetKHR(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 3, wr);
        pc.level = (int32_t)i;
        vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof pc, &pc);
        vkCmdDispatch(cmd, (std::max(1u, l.w >> i) + 7) / 8, (std::max(1u, l.h >> i) + 7) / 8, 1);
    }
}
/// Once a frame, first in its uploads (texture_begin_recording, no helper thread recording): the ones asked for made, each dyed as it is now
bool frame() {
    static uint64_t last = UINT64_MAX;
    if ((lives.empty() && wants.empty()) || last == frame_no) return false;
    last = frame_no;
    if (!ready()) { wants.clear(); return false; }
    bool fresh = false;
    std::erase_if(lives, [&](Live& l) {   // (its texture's image made anew, or its dye still again)
        if (l.from_image == l.from->image && char_dye::runs(l.entry) && frame_no - l.drawn <= kIdle) return false;
        let_go(l, rec_value);
        return fresh = true;
    });
    for (const Want& w : wants) {
        const bool had = std::any_of(lives.begin(), lives.end(), [&](const Live& l) { return l.from == w.from && l.entry == w.entry; });
        if (had || !char_dye::runs(w.entry)) continue;
        if (!make(w)) {
            refused.push_back({w.from->id, w.entry});
            logf("vk: a Rainbow colour's copy of texture %#llx (%ux%u, vk %d) could not be made: it stays still", (unsigned long long)w.from->gpu, w.from->width,
                 w.from->height, (int)w.format);
        }
    }
    wants.clear();
    bool any = false;
    std::vector<char_dye::Part> parts;
    for (Live& l : lives) {
        if (l.painted && frame_no - l.drawn > 2) continue;   // (not drawn lately: not seen, not painted. Its colour moves on when it is)
        if (!char_dye::parts_of(l.entry, parts)) continue;   // (not measured yet: its CPU copy does)
        const VkCommandBuffer cmd = upload_cmd();
        if (!any) full_barrier(cmd, "the Rainbow colours");
        any = true;
        paint(cmd, l, parts);
        if (!l.painted) l.painted = fresh = true;
    }
    if (any) descriptors_disturbed();
    return fresh;
}
}   // namespace dye_live
