// 课后作业 2-1 —— 用最小外接矩形（黄色框）框出金属零件（对应老师“练习4”效果）
//
// 思路：
//   1. 灰度 + 高斯平滑 + OTSU 二值化（零件亮、背景暗）
//   2. 闭运算把零件上的槽和孔填上，得到完整的零件区域
//   3. 取面积最大的外轮廓
//   4. minAreaRect 求最小外接矩形，用黄色画出 4 条边
//
// 输出：results/binary.png、rect.png、rect_4x.png（放大 4 倍便于查看）

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <opencv2/opencv.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// 用 imdecode/imencode 读写，避免中文路径下 imread/imwrite 失败
static cv::Mat readImage(const std::string& path) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    if (!in) return {};
    std::vector<uchar> buf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return buf.empty() ? cv::Mat() : cv::imdecode(buf, cv::IMREAD_COLOR);
}
static bool writeImage(const fs::path& path, const cv::Mat& img) {
    std::vector<uchar> buf;
    if (!cv::imencode(".png", img, buf)) return false;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(buf.data()), buf.size());
    return out.good();
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::string input = "images/part.png", outDir = "results";
    bool headless = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--headless") headless = true;
        else input = a;
    }

    cv::Mat src = readImage(input);
    if (src.empty()) { std::cerr << "读图失败: " << input << "\n"; return 1; }
    std::cout << "输入图片: " << input << "  (" << src.cols << " x " << src.rows << ")\n";

    // 1) 二值化
    cv::Mat gray, bin;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);
    double t = cv::threshold(gray, bin, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
    std::cout << "OTSU 阈值: " << t << "\n";

    // 2) 闭运算填孔
    cv::Mat k = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
    cv::morphologyEx(bin, bin, cv::MORPH_CLOSE, k);

    // 3) 最大外轮廓
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) { std::cerr << "未找到轮廓\n"; return 1; }
    size_t best = 0;
    for (size_t i = 1; i < contours.size(); ++i)
        if (cv::contourArea(contours[i]) > cv::contourArea(contours[best])) best = i;

    // 4) 最小外接矩形
    cv::RotatedRect rr = cv::minAreaRect(contours[best]);
    cv::Point2f p[4];
    rr.points(p);
    std::cout << "最小外接矩形: 中心 " << rr.center << "  尺寸 " << rr.size << "  角度 " << rr.angle << "°\n";

    // 在放大 4 倍的图上画，线条更清晰
    const int up = 4;
    cv::Mat big;
    cv::resize(src, big, cv::Size(), up, up, cv::INTER_CUBIC);
    for (int i = 0; i < 4; ++i)
        cv::line(big, p[i] * up, p[(i + 1) % 4] * up, cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
    cv::Mat canvas = src.clone();
    for (int i = 0; i < 4; ++i)
        cv::line(canvas, p[i], p[(i + 1) % 4], cv::Scalar(0, 255, 255), 1, cv::LINE_AA);

    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "binary.png", bin);
    writeImage(fs::u8path(outDir) / "rect.png", canvas);
    writeImage(fs::u8path(outDir) / "rect_4x.png", big);
    std::cout << "[保存] " << outDir << "/rect.png, rect_4x.png, binary.png\n";

    if (!headless) {
        cv::imshow("binary", bin);
        cv::imshow("src", big);
        cv::waitKey(0);
    }
    return 0;
}
