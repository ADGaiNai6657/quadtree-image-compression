#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

// 四元树只保存叶子的灰度均值，原图缓冲区仅在建树时使用。
template <std::unsigned_integral Pixel>
class QuadTree {
public:
    QuadTree(std::span<const Pixel> pixels,
             std::size_t width,
             std::size_t height,
             unsigned int threshold);

    auto restore() const -> std::vector<Pixel>;
    [[nodiscard]] auto nodeCount() const -> std::size_t;
    [[nodiscard]] auto leafCount() const -> std::size_t;

private:
    struct Region {
        std::size_t x;      //代表子图相较于原图的偏移量(同时作为下标)、宽高(从 1 开始计数)
        std::size_t y;
        std::size_t width;
        std::size_t height;
    };

    struct Node {
        Pixel average{};
        // 子节点顺序为左上、右上、左下、右下，空象限保留空指针。
        std::array<std::unique_ptr<Node>, 4> children{};
    };

    auto build(std::span<const Pixel> pixels,
               Region region,
               unsigned int threshold)
    -> std::unique_ptr<Node>;
    static auto split(Region region) -> std::array<Region, 4>;
    auto restoreRegion(const Node& node, Region region, std::span<Pixel> pixels) const -> void;

    std::size_t width_;     //代表全图有多大
    std::size_t height_;
    std::size_t nodeCount_ = 0;
    std::size_t leafCount_ = 0;
    std::unique_ptr<Node> root_;
};

#include "QuadTree.tpp"
