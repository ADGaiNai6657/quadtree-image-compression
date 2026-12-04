#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

template <std::unsigned_integral Pixel>
QuadTree<Pixel>::QuadTree(std::span<const Pixel> pixels,
                          std::size_t width,
                          std::size_t height,
                          const unsigned int threshold)
    : width_(width), height_(height) {
    static_assert(std::numeric_limits<Pixel>::digits == 8 || std::numeric_limits<Pixel>::digits == 16,
                  "Expected an 8- or 16-bit grayscale pixel");
    if (width == 0 || height == 0 || width > pixels.size() / height || width * height != pixels.size()) {
        throw std::invalid_argument("Image dimensions do not match the pixel buffer");
    }
    if (threshold == 0) {
        throw std::invalid_argument("The threshold must be positive");
    }
    root_ = build(pixels, {0, 0, width_, height_}, threshold);
}

template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::build(std::span<const Pixel> pixels,
                            Region region,
                            const unsigned int threshold)
    -> std::unique_ptr<Node> {
    auto node = std::make_unique<Node>();   //根节点
    ++nodeCount_;

    auto darkest = std::numeric_limits<Pixel>::max();
    Pixel brightest = 0;
    std::uint64_t sum = 0;
    for (std::size_t y = region.y; y < region.y + region.height; ++y) { //单位为行,一行行遍历子图
        const auto row = pixels.subspan(y * width_ + region.x, region.width);

        for (const auto pixel : row) {  //遍历子图的一行
            darkest = std::min(darkest, pixel); //0 - 255 越来越亮
            brightest = std::max(brightest, pixel);
            sum += pixel;
        }
    }

    // 灰度差严格小于阈值才停止，整数除法取均值的整数部分。
    if (static_cast<unsigned int>(brightest - darkest) < threshold) {
        node -> average = static_cast<Pixel>(sum / (region.width * region.height));
        ++leafCount_;
        return node;
    }

    //没有切分到阈值?接着递归拆分,直至找到
    const auto regions = split(region);
    for (std::size_t i = 0; i < regions.size(); ++i) {  // 0 .. 3
        if (regions[i].width != 0 && regions[i].height != 0) {  //当且仅当数据合法的时候尝试切分,切到0了直接return掉
            node -> children[i] = build(pixels, regions[i], threshold);
        }
    }
    return node;
}

template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::split(Region region) -> std::array<Region, 4> {
    // 奇数尺寸的额外一行或一列由于丢失精度而归到上半部或左半部。
    const auto right = region.width / 2;
    const auto bottom = region.height / 2;
    const auto left = region.width - right;
    const auto top = region.height - bottom;

    return {{{region.x, region.y, left, top},
             {region.x + left, region.y, right, top},
             {region.x, region.y + top, left, bottom},
             {region.x + left, region.y + top, right, bottom}}};
}

//restoreRegion函数的重签名,打包处理一个.tif
template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::restore() const -> std::vector<Pixel> {
    std::vector<Pixel> pixels(width_ * height_);
    restoreRegion(*root_, {0, 0, width_, height_}, pixels);
    return pixels;
}

template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::restoreRegion(const Node& node, Region region, std::span<Pixel> pixels) const -> void {
    //传入节点,并判断是否为叶子结点.只要发生划分,由于运算性质,其左上角必然为非空.故此判断是否为叶子结点(没有发生划分).如果是叶子结点(左上角为空),average
    // 只要发生划分，左上象限就非空。叶子用同一个均值填满整个区域。
    if (!node.children.front()) {   //是叶子?
        for (std::size_t y = region.y; y < region.y + region.height; ++y) { //行遍历
            auto row = pixels.subspan(y * width_ + region.x, region.width); //拿到那一行子图的视图
            std::fill(row.begin(), row.end(), node.average);    //是叶子? 使用average重新填充划分出来的子图
        }
        return;
    }

    //不是叶子?进行切分,并递归,直至找到叶子
    const auto regions = split(region);
    for (std::size_t i = 0; i < regions.size(); ++i) {
        if (node.children[i]) {
            restoreRegion(*node.children[i], regions[i], pixels);
        }
    }
}

template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::nodeCount() const -> std::size_t {
    return nodeCount_;
}

template <std::unsigned_integral Pixel>
auto QuadTree<Pixel>::leafCount() const -> std::size_t {
    return leafCount_;
}
