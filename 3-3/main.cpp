// ============================================================================
// 数字图像处理 第十一周课堂练习 3 —— 使用 Gamma 矫正提取欠曝图像中的隐藏文字
// ============================================================================
// 题目要求：
//   原图因曝光不足，暗部隐藏的文字几乎与黑色背景融为一体，肉眼难以分辨。
//   要求使用 Gamma 矫正并设置合适参数，将隐藏文字清晰还原出来。
//
// 算法思路与实验结论：
//   - 根据幂律变换 Output = Input ^ gamma，当 gamma < 1 时，曲线在低灰度区斜率极大，
//     可将压缩在极低亮度区间的像素大幅拉开，从而暴露暗部隐藏细节。
//   - 经多组参数测试，取 gamma = 0.25（有效清晰区间 0.15 ~ 0.30）效果最佳，
//     在画面右侧拱廊暗部墙面上可清晰观察到隐藏文字：“李竹老师超级帅”。
//
// 程序功能：
//   1. 使用查表法（LUT）对图像执行高速 Gamma 矫正
//   2. 保存最优参数结果图（gamma_best.png）、多参数四宫格对比图（gamma_grid.png）
//      及隐藏文字区域 2 倍放大图（hidden_text_roi.png）
//   3. 非 headless 模式下提供 OpenCV Trackbar 滑条，可实时拖动 gamma 参数交互观察
//
// 运行说明：
//   main.exe <输入欠曝图像路径> [--gamma <值>] [--out <输出目录>] [--headless]
// ============================================================================

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// 使用二进制流 + imdecode 读图，兼容 Windows 中文路径
static cv::Mat readImage(const std::string& path) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    if (!in) return {};
    std::vector<uchar> buf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return buf.empty() ? cv::Mat() : cv::imdecode(buf, cv::IMREAD_COLOR);
}

// 使用 imencode + 二进制流保存 PNG，兼容 Windows 中文路径
static bool writeImage(const fs::path& path, const cv::Mat& img) {
    std::vector<uchar> buf;
    if (!cv::imencode(".png", img, buf)) return false;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(buf.data()), buf.size());
    return out.good();
}

// ----------------------------------------------------------------------------
// 查表法（LUT）实现 Gamma 矫正（兼容单通道与 3 通道 8 位图像）
// ----------------------------------------------------------------------------
void gammaCorrectLUT(const cv::Mat& src, cv::Mat& dst, double gamma) {
    CV_Assert(src.depth() == CV_8U);
    dst.create(src.size(), src.type());

    // 步骤 1：预计算 [0, 255] 灰度级到目标像素值的 256 项查找表
    std::array<uchar, 256> Lut{};
    for (int i = 0; i < 256; ++i) {
        double input = static_cast<double>(i) / 255.0; // 归一化至 [0, 1]
        double output = std::pow(input, gamma);        // 幂律变换 Output = Input ^ gamma
        Lut[i] = cv::saturate_cast<uchar>(std::round(output * 255.0));
    }

    // 步骤 2：遍历图像所有像素，直接通过下标查表完成像素映射
    const int rows = src.rows;
    const int totalCols = src.cols * src.channels();
    for (int r = 0; r < rows; ++r) {
        const uchar* srcRow = src.ptr<uchar>(r);
        uchar* dstRow = dst.ptr<uchar>(r);
        for (int c = 0; c < totalCols; ++c) {
            dstRow[c] = Lut[srcRow[c]];
        }
    }
}

// 格式化 gamma 值为两位小数字符串
static std::string formatGamma(double g) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << g;
    return oss.str();
}

// 将图像缩放为统一宽度并叠加左上角参数标签，用于拼接多参数对比网格
static cv::Mat labeledThumb(const cv::Mat& img, const std::string& label, int w) {
    double scale = static_cast<double>(w) / img.cols;
    int h = cvRound(img.rows * scale);
    cv::Mat thumb;
    cv::resize(img, thumb, cv::Size(w, h), 0, 0, cv::INTER_AREA);
    cv::rectangle(thumb, cv::Rect(8, 8, 220, 32), cv::Scalar(20, 20, 20), cv::FILLED);
    cv::putText(thumb, label, cv::Point(16, 30), cv::FONT_HERSHEY_SIMPLEX, 0.68,
                cv::Scalar(80, 255, 160), 2, cv::LINE_AA);
    return thumb;
}

// Trackbar 实时调参回调所需的上下文数据
struct InteractiveCtx {
    cv::Mat src;            // 原始欠曝图像
    cv::Mat dst;            // 当前 gamma 下的矫正结果
    std::string winName;    // 显示窗口名称
    int gammaX100 = 25;     // 滑条整型刻度（实际 gamma = gammaX100 / 100.0）
};

// Trackbar 回调函数：滑条变化时实时重新计算 LUT 并刷新显示窗口
static void onGammaTrackbar(int pos, void* userdata) {
    auto* ctx = static_cast<InteractiveCtx*>(userdata);
    double g = std::max(pos, 1) / 100.0; // 避免 gamma = 0
    gammaCorrectLUT(ctx->src, ctx->dst, g);

    // 限制显示窗口最大宽度为 1100 像素，方便在屏幕上完整查看
    cv::Mat disp;
    double scale = std::min(1.0, 1100.0 / ctx->dst.cols);
    cv::resize(ctx->dst, disp, cv::Size(), scale, scale, cv::INTER_AREA);
    std::string text = "gamma = " + formatGamma(g) + "  (Press 's' to save, ESC to quit)";
    cv::rectangle(disp, cv::Rect(10, 10, 520, 34), cv::Scalar(20, 20, 20), cv::FILLED);
    cv::putText(disp, text, cv::Point(18, 33), cv::FONT_HERSHEY_SIMPLEX, 0.62,
                cv::Scalar(80, 255, 160), 1, cv::LINE_AA);
    cv::imshow(ctx->winName, disp);
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); // 设置控制台 UTF-8 编码
#endif
    std::string inputPath = "hidden.jpg";
    std::string outDir = "results";
    double bestGamma = 0.25; // 默认最优参数（暗部文字“李竹老师超级帅”最清晰）
    bool headless = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--gamma" && i + 1 < argc) bestGamma = std::stod(argv[++i]);
        else if (a == "--headless") headless = true;
        else inputPath = a;
    }

    // 1. 读取曝光不足的原始图像
    cv::Mat src = readImage(inputPath);
    if (src.empty()) {
        std::cerr << "读图失败，请传入正确的图像路径: " << inputPath << "\n";
        return 1;
    }

    std::cout << "================ 练习 3：提取欠曝隐藏文字 ================\n";
    std::cout << "输入图像: " << inputPath << " (" << src.cols << " x " << src.rows << ")\n";
    std::cout << "采用参数: gamma = " << formatGamma(bestGamma) << "\n";

    // 2. 使用最优参数（gamma = 0.25）执行 LUT Gamma 矫正
    cv::Mat bestImg;
    gammaCorrectLUT(src, bestImg, bestGamma);

    // 3. 批量测试 4 组典型参数（0.15 / 0.25 / 0.35 / 0.50）并拼成 2x2 对比图
    const std::vector<double> testGammas = {0.15, 0.25, 0.35, 0.50};
    std::vector<cv::Mat> thumbs;
    for (double g : testGammas) {
        cv::Mat tmp;
        gammaCorrectLUT(src, tmp, g);
        thumbs.push_back(labeledThumb(tmp, "gamma = " + formatGamma(g), 640));
    }
    cv::Mat topRow, botRow, grid;
    cv::hconcat(thumbs[0], thumbs[1], topRow);
    cv::hconcat(thumbs[2], thumbs[3], botRow);
    cv::vconcat(topRow, botRow, grid);

    // 4. 裁切右侧拱廊暗部隐藏文字所在区域并双三次插值放大 2 倍，便于核验文字内容
    cv::Rect textRoi(
        static_cast<int>(bestImg.cols * 0.62),
        static_cast<int>(bestImg.rows * 0.28),
        static_cast<int>(bestImg.cols * 0.35),
        static_cast<int>(bestImg.rows * 0.24)
    );
    textRoi &= cv::Rect(0, 0, bestImg.cols, bestImg.rows); // 安全裁切边界，防止越界
    cv::Mat roiZoom;
    cv::resize(bestImg(textRoi), roiZoom, cv::Size(), 2.0, 2.0, cv::INTER_CUBIC);

    // 5. 保存结果图像
    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "gamma_best.png", bestImg);
    writeImage(fs::u8path(outDir) / "gamma_grid.png", grid);
    writeImage(fs::u8path(outDir) / "hidden_text_roi.png", roiZoom);
    std::cout << "[已保存] " << outDir << "/gamma_best.png, gamma_grid.png, hidden_text_roi.png\n";

    // 6. 非 headless 模式下启动交互窗口，支持滑条实时调节 gamma 值
    if (!headless) {
        InteractiveCtx ctx;
        ctx.src = src;
        ctx.winName = "Ex3 - Gamma Correction (Hidden Text)";
        ctx.gammaX100 = std::clamp(cvRound(bestGamma * 100.0), 1, 250);

        cv::namedWindow(ctx.winName, cv::WINDOW_AUTOSIZE);
        cv::createTrackbar("Gamma x100", ctx.winName, &ctx.gammaX100, 250, onGammaTrackbar, &ctx);
        onGammaTrackbar(ctx.gammaX100, &ctx);

        while (true) {
            int key = cv::waitKey(30);
            if (key == 27 || key == 'q' || key == 'Q') break; // ESC 或 q 退出
            if (key == 's' || key == 'S') {                   // 按 s 保存当前参数结果
                double g = std::max(ctx.gammaX100, 1) / 100.0;
                fs::path savePath = fs::u8path(outDir) / ("gamma_" + formatGamma(g) + ".png");
                writeImage(savePath, ctx.dst);
                std::cout << "[手动保存] " << savePath.u8string() << "\n";
            }
        }
    }
    return 0;
}
