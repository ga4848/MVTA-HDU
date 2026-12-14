// ============================================================================
// 数字图像处理 第十一周课堂练习 2 —— 3 通道彩色图像直方图均衡
// ============================================================================
// 题目要求：
//   OpenCV 原函数 equalizeHist(srcMat, dstMat) 仅支持 8 位单通道（CV_8UC1）图像，
//   要求在此基础上扩展实现能够处理 3 通道彩色图像（CV_8UC3）的直方图均衡。
//
// 实现方案：
//   1. 方法 A（题目核心要求，equalizeHistColorBGR）：
//      cv::split() 拆分为 B、G、R 三个 8 位单通道 -> 分别调用 cv::equalizeHist()
//      -> cv::merge() 合并为 3 通道彩色图像。
//      特点：直接复用单通道函数，对比度拉伸充分；但三通道独立映射可能引起一定色偏。
//   2. 方法 B（保色进阶对比，equalizeHistColorYCrCb）：
//      BGR 转 YCrCb 色彩空间 -> 仅对亮度通道 Y 调用 cv::equalizeHist()，保持色度 Cr/Cb 不变
//      -> 合并并转回 BGR。
//      特点：在显著提升亮度对比度的同时尽量维持原始色调，减少色彩失真。
//
// 运行说明：
//   main.exe <输入彩色图像路径> [--out <输出目录>] [--headless]
// ============================================================================

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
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
// 方法 A（核心要求）：BGR 分通道直方图均衡
// 思路：拆分 3 通道 -> 逐通道调用 OpenCV 原生 equalizeHist -> 合并为 3 通道
// ----------------------------------------------------------------------------
void equalizeHistColorBGR(const cv::Mat& srcMat, cv::Mat& dstMat) {
    CV_Assert(srcMat.depth() == CV_8U); // equalizeHist 要求 8 位无符号图像

    // 若输入本身为单通道，直接调用原生 equalizeHist
    if (srcMat.channels() == 1) {
        cv::equalizeHist(srcMat, dstMat);
        return;
    }
    CV_Assert(srcMat.channels() == 3);

    // 步骤 1：将 3 通道 BGR 图像拆分为 B、G、R 三个独立的 8 位单通道矩阵
    std::vector<cv::Mat> channels;
    cv::split(srcMat, channels);

    // 步骤 2：对每个单通道分别执行直方图均衡
    for (int i = 0; i < 3; ++i) {
        cv::equalizeHist(channels[i], channels[i]);
    }

    // 步骤 3：将均衡后的三个单通道重新合并为 3 通道彩色图像
    cv::merge(channels, dstMat);
}

// ----------------------------------------------------------------------------
// 方法 B（保色扩展）：YCrCb 亮度通道直方图均衡
// 思路：转换到 YCrCb 空间后仅均衡亮度分量 Y，保持色度 Cr/Cb 不变，避免偏色
// ----------------------------------------------------------------------------
void equalizeHistColorYCrCb(const cv::Mat& srcMat, cv::Mat& dstMat) {
    CV_Assert(srcMat.type() == CV_8UC3);

    // 步骤 1：BGR -> YCrCb（分离亮度 Y 与红/蓝色度 Cr、Cb）
    cv::Mat ycrcb;
    cv::cvtColor(srcMat, ycrcb, cv::COLOR_BGR2YCrCb);

    // 步骤 2：拆分通道，仅对第 0 通道（亮度 Y）做直方图均衡
    std::vector<cv::Mat> channels;
    cv::split(ycrcb, channels);
    cv::equalizeHist(channels[0], channels[0]);

    // 步骤 3：合并通道并转换回 BGR 彩色空间
    cv::merge(channels, ycrcb);
    cv::cvtColor(ycrcb, dstMat, cv::COLOR_YCrCb2BGR);
}

// 绘制 3 通道 BGR 颜色直方图，直观展示直方图均衡前后的灰度分布扩展效果
static cv::Mat drawColorHistogram(const cv::Mat& img, int histW, int histH) {
    std::vector<cv::Mat> bgr;
    cv::split(img, bgr);

    int histSize = 256;                        // 256 个灰度级区间 [0, 255]
    float range[] = {0.0f, 256.0f};            // OpenCV 直方图上界为开区间
    const float* histRange = {range};
    cv::Mat bHist, gHist, rHist;
    cv::calcHist(&bgr[0], 1, nullptr, cv::Mat(), bHist, 1, &histSize, &histRange);
    cv::calcHist(&bgr[1], 1, nullptr, cv::Mat(), gHist, 1, &histSize, &histRange);
    cv::calcHist(&bgr[2], 1, nullptr, cv::Mat(), rHist, 1, &histSize, &histRange);

    // 取 98% 分位作为纵轴归一化上限，防止大面积纯黑/纯白像素尖峰压扁其余分布
    auto clipMax = [](const cv::Mat& h) {
        std::vector<float> vals(h.begin<float>(), h.end<float>());
        std::sort(vals.begin(), vals.end());
        float p98 = vals[static_cast<size_t>(vals.size() * 0.98)];
        return std::max(p98, 1.0f);
    };
    float normTop = std::max({clipMax(bHist), clipMax(gHist), clipMax(rHist)});

    cv::Mat canvas(histH, histW, CV_8UC3, cv::Scalar(24, 24, 24));
    const int marginB = 20;
    const int plotH = histH - marginB - 10;

    // 绘制水平背景参考网格线
    for (int g = 1; g <= 3; ++g) {
        int y = 10 + plotH * g / 4;
        cv::line(canvas, cv::Point(0, y), cv::Point(histW, y), cv::Scalar(48, 48, 48), 1);
    }

    // 分别绘制蓝、绿、红三通道的折线直方图
    auto drawCurve = [&](const cv::Mat& h, const cv::Scalar& color) {
        for (int i = 1; i < histSize; ++i) {
            int x0 = cvRound((i - 1) * static_cast<double>(histW - 1) / (histSize - 1));
            int x1 = cvRound(i * static_cast<double>(histW - 1) / (histSize - 1));
            float v0 = std::min(h.at<float>(i - 1), normTop) / normTop;
            float v1 = std::min(h.at<float>(i), normTop) / normTop;
            int y0 = 10 + plotH - cvRound(v0 * plotH);
            int y1 = 10 + plotH - cvRound(v1 * plotH);
            cv::line(canvas, cv::Point(x0, y0), cv::Point(x1, y1), color, 2, cv::LINE_AA);
        }
    };
    drawCurve(bHist, cv::Scalar(255, 130, 60)); // B 通道（蓝色）
    drawCurve(gHist, cv::Scalar(80, 230, 80));  // G 通道（绿色）
    drawCurve(rHist, cv::Scalar(70, 70, 255));  // R 通道（红色）

    // 标注横轴灰度刻度 0 / 128 / 255
    cv::putText(canvas, "0", cv::Point(4, histH - 5), cv::FONT_HERSHEY_SIMPLEX, 0.42,
                cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
    cv::putText(canvas, "128", cv::Point(histW / 2 - 14, histH - 5), cv::FONT_HERSHEY_SIMPLEX, 0.42,
                cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
    cv::putText(canvas, "255", cv::Point(histW - 30, histH - 5), cv::FONT_HERSHEY_SIMPLEX, 0.42,
                cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
    return canvas;
}

// 生成单列展示面板（标题栏 + 缩放后图像 + 下方对应三通道直方图）
static cv::Mat makeColumnPanel(const cv::Mat& img, const std::string& title, int targetW) {
    double scale = static_cast<double>(targetW) / img.cols;
    int targetH = cvRound(img.rows * scale);
    cv::Mat resized;
    cv::resize(img, resized, cv::Size(targetW, targetH), 0, 0, cv::INTER_AREA);

    const int barH = 34;
    const int histH = 160;
    cv::Mat titleBar(barH, targetW, CV_8UC3, cv::Scalar(35, 35, 35));
    cv::putText(titleBar, title, cv::Point(10, 23), cv::FONT_HERSHEY_SIMPLEX, 0.58,
                cv::Scalar(240, 240, 240), 1, cv::LINE_AA);

    cv::Mat hist = drawColorHistogram(img, targetW, histH);
    cv::Mat col;
    cv::vconcat(std::vector<cv::Mat>{titleBar, resized, hist}, col);
    return col;
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); // 设置控制台 UTF-8 编码
#endif
    std::string inputPath = "corridor.jpg";
    std::string outDir = "results";
    bool headless = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--headless") headless = true;
        else inputPath = a;
    }

    // 1. 读取 3 通道彩色原图
    cv::Mat src = readImage(inputPath);
    if (src.empty()) {
        std::cerr << "读图失败，请传入正确的彩色图像路径: " << inputPath << "\n";
        return 1;
    }

    std::cout << "================ 练习 2：3 通道直方图均衡 ================\n";
    std::cout << "输入图像: " << inputPath << " (" << src.cols << " x " << src.rows
              << ", 通道数: " << src.channels() << ")\n";

    // 2. 分别执行 BGR 分通道直方图均衡与 YCrCb 亮度通道直方图均衡
    cv::Mat eqBGR, eqYCrCb;
    equalizeHistColorBGR(src, eqBGR);
    equalizeHistColorYCrCb(src, eqYCrCb);

    // 3. 打印均衡前后的通道均值和标准差，量化验证动态范围拉伸效果
    auto printStats = [](const std::string& label, const cv::Mat& img) {
        cv::Scalar meanVal, stdVal;
        cv::meanStdDev(img, meanVal, stdVal);
        std::cout << "  [" << label << "] 通道均值 (B,G,R)=("
                  << cvRound(meanVal[0]) << "," << cvRound(meanVal[1]) << "," << cvRound(meanVal[2])
                  << ")  标准差=("
                  << cvRound(stdVal[0]) << "," << cvRound(stdVal[1]) << "," << cvRound(stdVal[2])
                  << ")\n";
    };
    printStats("原图", src);
    printStats("BGR 分通道均衡", eqBGR);
    printStats("YCrCb 亮度通道均衡", eqYCrCb);

    // 4. 拼接三列对比图（上方原图/均衡图，下方对应直方图）
    const int panelW = 460;
    cv::Mat colOrig = makeColumnPanel(src, "Original (3-Channel)", panelW);
    cv::Mat colBGR = makeColumnPanel(eqBGR, "BGR Split equalizeHist", panelW);
    cv::Mat colYCrCb = makeColumnPanel(eqYCrCb, "YCrCb Y-Channel equalizeHist", panelW);
    cv::Mat sep(colOrig.rows, 8, CV_8UC3, cv::Scalar(18, 18, 18));

    cv::Mat compare;
    cv::hconcat(std::vector<cv::Mat>{colOrig, sep, colBGR, sep, colYCrCb}, compare);

    // 5. 保存结果图像
    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "eq_bgr.png", eqBGR);
    writeImage(fs::u8path(outDir) / "eq_ycrcb.png", eqYCrCb);
    writeImage(fs::u8path(outDir) / "compare.png", compare);
    std::cout << "[已保存] " << outDir << "/eq_bgr.png, eq_ycrcb.png, compare.png\n";

    // 6. 非 headless 模式下弹窗展示对比图
    if (!headless) {
        cv::imshow("Ex2 - 3-Channel Histogram Equalization", compare);
        cv::waitKey(0);
    }
    return 0;
}
