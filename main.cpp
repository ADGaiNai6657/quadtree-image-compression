#include "quadtree/QuadTree.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>

#include <opencv2/core/mat.hpp>
#include <opencv2/imgcodecs.hpp>

int main(int argc, char* argv[]) {
    //输入非法,必须传入图片路径,选择传入输出路径
    if (argc < 2 || argc > 3) {
        std::cerr << "用法 " << argv[0] << " <输入图像> [输出目录，默认 output]\n";
        return 1;
    }

    try {
        const std::filesystem::path inputPath = argv[1];
        const std::filesystem::path outputDirectory = argc == 3 ? argv[2] : "output";

        // OpenCV 将输入解码成 8 位灰度图。四元树使用连续的像素缓冲区。
        auto image = cv::imread(inputPath.string(), cv::IMREAD_GRAYSCALE);
        if (image.empty()) {
            throw std::runtime_error("无法读取图像 " + inputPath.string());
        }
        if (!image.isContinuous()) {
            image = image.clone();
        }
        using Pixel = std::uint8_t;
        const std::span<const Pixel> pixels(image.ptr<Pixel>(), image.total());
        std::filesystem::create_directories(outputDirectory);

        // 每个阈值都从同一幅原图重新建树、还原和保存。
        constexpr std::array thresholds{30U, 50U, 100U};
        for (const auto threshold : thresholds) {
            const QuadTree<Pixel> tree(pixels, image.cols, image.rows, threshold);
            auto restored = tree.restore();
            const cv::Mat restoredImage(image.rows, image.cols, CV_8UC1, restored.data());
            const auto filename = inputPath.stem().string() + "-d" + std::to_string(threshold) + ".tif";
            const auto outputPath = outputDirectory / filename;
            if (!cv::imwrite(outputPath.string(), restoredImage)) {
                throw std::runtime_error("无法保存图像 " + outputPath.string());
            }
            std::cout << "d=" << threshold << "  节点=" << tree.nodeCount()
                      << "  叶子=" << tree.leafCount() << "  " << outputPath.string() << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
