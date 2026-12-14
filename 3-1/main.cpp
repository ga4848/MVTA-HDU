// ============================================================================
// 数字图像处理 第十一周课堂练习 1 —— 实现 Gamma 矫正（像素遍历法 + 查表法 LUT）
// ============================================================================
// 数学原理：
//   对 8 位图像像素值 I ∈ [0, 255]，Gamma 矫正包含三步：
//     1. 归一化到 [0, 1]：Input = I / 255.0
//     2. 幂律变换       ：Output = Input ^ gamma
//     3. 还原到 [0, 255]：Intensity = round(Output * 255.0)
//   参数含义：
//     - gamma < 1（如 0.50）：拉伸暗部灰度动态范围，图像变亮，暗部细节更清晰
//     - gamma > 1（如 2.20）：压缩暗部、拉伸亮部层次，图像变暗，亮部对比更强
//
// 两种实现方法对比：
//   1. 像素遍历法（gammaCorrectPixel）：逐像素执行 pow()，共计算 H*W*C 次幂运算
//   2. 查表法    （gammaCorrectLUT）  ：预先构造 256 长度查询表 Lut[256]（仅 256 次 pow()），
//                                       遍历像素时直接以原像素值为下标查表赋值
//   两者输出结果完全一致（最大像素误差为 0），但查表法速度大幅领先。
//
// 运行说明：
//   默认读取同级或指定路径的图像：main.exe <输入图像路径> [--gamma <值>] [--out <输出目录>] [--headless]
// ============================================================================

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <opencv2/opencv.hpp>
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

// 使用二进制流 + imdecode 读取图像，避免 Windows 中文路径下 cv::imread 失败
static cv::Mat readImage(const std::string& path, int flags = cv::IMREAD_COLOR) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    if (!in) return {};
    std::vector<uchar> buf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return buf.empty() ? cv::Mat() : cv::imdecode(buf, flags);
}

// 使用 imencode + 二进制流保存 PNG 图像，避免中文路径下 cv::imwrite 失败
static bool writeImage(const fs::path& path, const cv::Mat& img) {
    std::vector<uchar> buf;
    if (!cv::imencode(".png", img, buf)) return false;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(buf.data()), buf.size());
    return out.good();
}

// ----------------------------------------------------------------------------
// 方法 1：遍历所有像素实现 Gamma 矫正
// 兼容 8 位单通道（CV_8UC1）及 8 位多通道（CV_8UC3）图像
// ----------------------------------------------------------------------------
void gammaCorrectPixel(const cv::Mat& src, cv::Mat& dst, double gamma) {
    CV_Assert(src.depth() == CV_8U);   // 仅处理 8 位无符号整型像素 [0, 255]
    dst.create(src.size(), src.type());

    const int rows = src.rows;
    const int totalCols = src.cols * src.channels(); // 按行展开所有通道，统一处理灰度与彩色图

    for (int r = 0; r < rows; ++r) {
        const uchar* srcRow = src.ptr<uchar>(r);     // 获取源图像第 r 行首指针
        uchar* dstRow = dst.ptr<uchar>(r);           // 获取目标图像第 r 行首指针
        for (int c = 0; c < totalCols; ++c) {
            // 步骤 1：将像素值归一化到 [0, 1] 之间
            double input = static_cast<double>(srcRow[c]) / 255.0;
            // 步骤 2：计算幂律变换 Output = Input ^ gamma
            double output = std::pow(input, gamma);
            // 步骤 3：还原到 [0, 255]，四舍五入并安全截断为 uchar
            dstRow[c] = cv::saturate_cast<uchar>(std::round(output * 255.0));
        }
    }
}

// ----------------------------------------------------------------------------
// 方法 2：查表法（LUT, Look-Up Table）实现 Gamma 矫正
// 先构造长度 256 的映射表 Lut[256]，再遍历图像直接查表替换像素值
// ----------------------------------------------------------------------------
void gammaCorrectLUT(const cv::Mat& src, cv::Mat& dst, double gamma) {
    CV_Assert(src.depth() == CV_8U);
    dst.create(src.size(), src.type());

    // 第一阶段：建立查询表数组 Lut（size == 256），遍历所有可能灰度级 [0, 255]
    std::array<uchar, 256> Lut{};
    for (int i = 0; i < 256; ++i) {
        // 步骤 1：下标值归一化到 [0, 1] 之间
        double input = static_cast<double>(i) / 255.0;
        // 步骤 2：计算幂律变换 Output = Input ^ gamma
        double output = std::pow(input, gamma);
        // 步骤 3：Lut[i] = Output * 255
        Lut[i] = cv::saturate_cast<uchar>(std::round(output * 255.0));
    }

    // 第二阶段：遍历所有像素，以原像素值作为下标直接从 Lut 读出变换后的像素值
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

// 为图像顶部添加深色标题栏，便于横向拼接对比展示
static cv::Mat addTitleBar(const cv::Mat& img, const std::string& title) {
    cv::Mat bgr;
    if (img.channels() == 1) {
        cv::cvtColor(img, bgr, cv::COLOR_GRAY2BGR);
    } else if (img.channels() == 4) {
        cv::cvtColor(img, bgr, cv::COLOR_BGRA2BGR);
    } else {
        bgr = img.clone();
    }
    const int barH = 34;
    cv::Mat panel(bgr.rows + barH, bgr.cols, CV_8UC3, cv::Scalar(35, 35, 35));
    bgr.copyTo(panel(cv::Rect(0, barH, bgr.cols, bgr.rows)));
    cv::putText(panel, title, cv::Point(10, 23), cv::FONT_HERSHEY_SIMPLEX, 0.62,
                cv::Scalar(240, 240, 240), 1, cv::LINE_AA);
    return panel;
}

// 格式化浮点 gamma 值为两位小数字符串
static std::string formatGamma(double g) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << g;
    return oss.str();
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); // 设置控制台 UTF-8 编码，避免中文日志乱码
#endif
    // 默认参数配置
    std::string inputPath = "face.png";
    std::string outDir = "results";
    double gammaBright = 0.50;   // gamma < 1：暗部提亮演示
    double gammaDark = 2.20;     // gamma > 1：整体压暗演示
    bool headless = false;       // --headless 时不弹窗，仅保存结果文件

    // 解析命令行参数
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) {
            outDir = argv[++i];
        } else if (a == "--gamma" && i + 1 < argc) {
            gammaBright = std::stod(argv[++i]);
        } else if (a == "--headless") {
            headless = true;
        } else {
            inputPath = a;
        }
    }

    // 1. 读取输入图像
    cv::Mat raw = readImage(inputPath, cv::IMREAD_COLOR);
    if (raw.empty()) {
        std::cerr << "读图失败，请传入正确的图像路径: " << inputPath << "\n";
        return 1;
    }

    // 若三通道像素完全相等（灰度图保存为 RGB），自动转为单通道以贴合单通道演示；彩色图则保留 3 通道
    cv::Mat src;
    std::vector<cv::Mat> ch;
    cv::split(raw, ch);
    if (cv::norm(ch[0], ch[1], cv::NORM_INF) == 0 && cv::norm(ch[1], ch[2], cv::NORM_INF) == 0) {
        src = ch[0].clone();
    } else {
        src = raw;
    }

    std::cout << "================ 练习 1：Gamma 矫正 ================\n";
    std::cout << "输入图像: " << inputPath << " (" << src.cols << " x " << src.rows
              << ", 通道数: " << src.channels() << ")\n";

    // 2. 分别执行像素遍历法与查表法，并统计 100 次平均耗时进行性能对比
    cv::Mat dstPixel, dstLut;
    const int loops = 100;

    int64 t0 = cv::getTickCount();
    for (int k = 0; k < loops; ++k) {
        gammaCorrectPixel(src, dstPixel, gammaBright);
    }
    double pixelMs = (cv::getTickCount() - t0) * 1000.0 / cv::getTickFrequency() / loops;

    int64 t1 = cv::getTickCount();
    for (int k = 0; k < loops; ++k) {
        gammaCorrectLUT(src, dstLut, gammaBright);
    }
    double lutMs = (cv::getTickCount() - t1) * 1000.0 / cv::getTickFrequency() / loops;

    // 3. 校验两种方法输出图像的最大逐像素绝对误差（理论上应严格为 0）
    double maxDiff = cv::norm(dstPixel, dstLut, cv::NORM_INF);
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "[方法一致性校验] gamma = " << gammaBright
              << "，像素遍历法 vs 查表法最大像素差 = " << maxDiff
              << (maxDiff == 0.0 ? " (完全一致)" : " (存在差异)") << "\n";
    std::cout << "[性能对比（100次平均）]\n";
    std::cout << "  - 像素遍历法 (pow 逐像素): " << pixelMs << " ms / 帧\n";
    std::cout << "  - 查表法     (LUT 256表): " << lutMs << " ms / 帧\n";
    if (lutMs > 1e-9) {
        std::cout << "  - 加速比                : " << std::setprecision(2)
                  << (pixelMs / lutMs) << "x\n";
    }

    // 4. 额外生成 gamma > 1 的压暗结果，并拼接“原图 | 亮化 | 暗化”三联对比图
    cv::Mat dstDark;
    gammaCorrectLUT(src, dstDark, gammaDark);

    const int gap = 10;
    cv::Mat pOrig = addTitleBar(src, "Original (gamma=1.00)");
    cv::Mat pBright = addTitleBar(dstLut, "LUT Gamma=" + formatGamma(gammaBright));
    cv::Mat pDark = addTitleBar(dstDark, "LUT Gamma=" + formatGamma(gammaDark));
    cv::Mat sep(pOrig.rows, gap, CV_8UC3, cv::Scalar(200, 235, 200));

    cv::Mat compare;
    cv::hconcat(std::vector<cv::Mat>{pOrig, sep, pBright, sep, pDark}, compare);

    // 5. 保存所有输出结果
    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "gamma_pixel.png", dstPixel);
    writeImage(fs::u8path(outDir) / "gamma_lut_bright.png", dstLut);
    writeImage(fs::u8path(outDir) / "gamma_lut_dark.png", dstDark);
    writeImage(fs::u8path(outDir) / "compare.png", compare);
    std::cout << "[已保存] " << outDir
              << "/gamma_pixel.png, gamma_lut_bright.png, gamma_lut_dark.png, compare.png\n";

    // 6. 非 headless 模式下弹窗显示对比结果
    if (!headless) {
        cv::imshow("Ex1 - Gamma Correction Comparison", compare);
        cv::waitKey(0);
    }
    return 0;
}
