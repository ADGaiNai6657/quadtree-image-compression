#include "quadtree/QuadTree.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include <opencv2/core/mat.hpp>
#include <opencv2/core/utils/logger.hpp>
#include <opencv2/imgcodecs.hpp>

namespace fs = std::filesystem;

namespace {

auto isTiff(const fs::path& path) -> bool {
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),//将扩展名置小写
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == ".tif" || extension == ".tiff";
}

auto isWithin(const fs::path& path, const fs::path& directory) -> bool {
    std::error_code error;
    const auto normalizedPath = fs::weakly_canonical(path, error);
    if (error) {
        return false;
    }
    const auto normalizedDirectory = fs::weakly_canonical(directory, error);
    if (error) {
        return false;
    }

    auto pathIt = normalizedPath.begin();
    for (auto directoryIt = normalizedDirectory.begin(); directoryIt != normalizedDirectory.end();
         ++directoryIt, ++pathIt) {
        if (pathIt == normalizedPath.end() || *pathIt != *directoryIt) {
            return false;
        }
    }
    return true;
}

auto collectTiffFiles(const fs::path& directory) -> std::vector<fs::path> {
    std::vector<fs::path> files;
    std::error_code error;
    for (fs::recursive_directory_iterator it(directory, fs::directory_options::skip_permission_denied, error), end;
         it != end; it.increment(error)) {
        if (error) {
            std::cerr << "遍历目录时出错: " << error.message() << '\n';
            error.clear();
            continue;
        }

        std::error_code typeError;
        if (it->is_regular_file(typeError) && isTiff(it->path())) {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

void processImage(const fs::path& inputPath, const fs::path& outputDirectory) {
    // OpenCV 将输入解码成 8 位灰度图。四元树使用连续的像素缓冲区。
    auto image = cv::imread(inputPath.string(), cv::IMREAD_GRAYSCALE);
    if (image.empty()) {
        throw std::runtime_error("无法读取图像 " + inputPath.string());
    }
    if (!image.isContinuous()) {
        image = image.clone();
    }
    using Pixel = std::uint8_t;
    const std::span<const Pixel> pixels(image.ptr<Pixel>(), image.total()); //打包一张tif,使用打包过的pointer遍历tif中的每一个pixel
    fs::create_directories(outputDirectory);

    // 每个阈值都从同一幅原图重新建树、还原和保存。
    constexpr std::array thresholds{30U, 50U, 100U};
    for (const auto threshold : thresholds) {
        const QuadTree<Pixel> tree(pixels, image.cols, image.rows, threshold);
        auto restored = tree.restore(); //处理一个tif
        const cv::Mat restoredImage(image.rows, image.cols, CV_8UC1, restored.data());  //将一位数组打包成cv处理的二维数组
        const auto filename = inputPath.stem().string() + "-d" + std::to_string(threshold) + ".tif";    //用于对外输出和命名输出的文件
        const auto outputPath = outputDirectory / filename;
        if (!cv::imwrite(outputPath.string(), restoredImage)) {
            throw std::runtime_error("无法保存图像 " + outputPath.string());
        }
        std::cout << "d=" << threshold << "  节点=" << tree.nodeCount()
                  << "  叶子=" << tree.leafCount() << "  " << outputPath.string() << '\n';
    }
}

} // namespace

int main(int argc, char* argv[]) {
    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_ERROR);

    // 输入非法，必须传入图片或目录路径，可选传入输出路径。
    if (argc < 2 || argc > 3) {
        std::cerr << "用法 " << argv[0] << " <输入图像或目录> [输出目录，默认在输入旁边生成 output]\n";
        return 1;
    }

    try {
        const fs::path inputPath = argv[1];
        const bool inputIsDirectory = fs::is_directory(inputPath);
        const bool inputIsRegularFile = fs::is_regular_file(inputPath);
        if (!inputIsDirectory && !inputIsRegularFile) {
            throw std::runtime_error("输入路径不存在或类型不支持 " + inputPath.string());
        }

        const fs::path outputDirectory = argc == 3
            ? fs::path(argv[2])
            : (inputIsDirectory ? inputPath / "output" : inputPath.parent_path() / "output");
        std::cout << "输出目录: " << fs::absolute(outputDirectory).lexically_normal().string() << '\n';

        std::vector<fs::path> files;
        fs::path inputRoot;

        if (inputIsDirectory) {
            inputRoot = inputPath;
            files = collectTiffFiles(inputPath);
            std::erase_if(files, [&](const fs::path& file) { return isWithin(file, outputDirectory); });
        } else {
            files.push_back(inputPath);
        }

        if (files.empty()) {
            throw std::runtime_error("未找到可处理的 .tif/.tiff 文件");
        }

        std::size_t succeeded = 0;
        std::size_t failed = 0;
        for (const auto& file : files) {
            fs::path targetDirectory = outputDirectory;
            if (!inputRoot.empty()) {
                targetDirectory /= fs::relative(file, inputRoot).parent_path();
            }

            try {
                processImage(file, targetDirectory);
                ++succeeded;
            } catch (const std::exception& error) {
                ++failed;
                std::cerr << file.string() << ": " << error.what() << '\n';
            }
        }

        std::cout << "成功 " << succeeded << " 个，失败 " << failed << " 个\n";
        return failed == 0 ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}