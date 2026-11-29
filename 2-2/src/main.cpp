// 课后作业 2-2 —— Canny + 霍夫直线检测零件的上下两条长边（对应老师“练习3”效果）
//
// 思路：
//   1. 灰度 + 高斯平滑 + Canny 得到边缘图（即老师截图左边的 canny 窗口）
//   2. HoughLines 标准霍夫变换，阈值从高到低尝试
//   3. 以票数最高的直线为基准，找一条“角度相差 < 5° 且距离足够远”的直线
//      —— 这两条就是零件的上下长边
//   4. 把两条直线延长贯穿整幅图，用黄色画出（即老师截图右边的效果）
//
// 输出：results/edges.png、lines.png、lines_4x.png

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <opencv2/opencv.hpp>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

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

// (rho, theta) 直线画成贯穿整幅图的线段，scale 为显示放大倍数
static void drawPolarLine(cv::Mat& img, float rho, float theta, double scale) {
    double a = std::cos(theta), b = std::sin(theta);
    double x0 = a * rho * scale, y0 = b * rho * scale;
    double L = 2.0 * (img.cols + img.rows);
    cv::Point p1(cvRound(x0 - L * b), cvRound(y0 + L * a));
    cv::Point p2(cvRound(x0 + L * b), cvRound(y0 - L * a));
    cv::line(img, p1, p2, cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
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

    // 原图很小（约 100 像素宽），放大 4 倍再做边缘检测，霍夫投票更稳定
    const int up = 4;
    cv::Mat big, gray, edges;
    cv::resize(src, big, cv::Size(), up, up, cv::INTER_CUBIC);
    cv::cvtColor(big, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);
    cv::Canny(gray, edges, 50, 150);

    // 阈值从高到低，直到找到一对平行且相距足够远的直线
    float r1 = 0, t1 = 0, r2 = 0, t2 = 0;
    bool found = false;
    for (int th = edges.cols / 2; th >= 20 && !found; th -= 5) {
        std::vector<cv::Vec2f> lines;
        cv::HoughLines(edges, lines, 1, CV_PI / 180, th);
        if (lines.size() < 2) continue;
        r1 = lines[0][0]; t1 = lines[0][1];             // 票数最高的作基准
        for (size_t i = 1; i < lines.size(); ++i) {
            float r = lines[i][0], t = lines[i][1];
            // (rho, theta) 与 (-rho, theta±π) 是同一条线，统一到基准附近
            if (std::fabs(t - t1) > CV_PI / 2) { r = -r; t += (t > t1) ? -(float)CV_PI : (float)CV_PI; }
            bool parallel = std::fabs(t - t1) < CV_PI / 180 * 5;
            bool farAway  = std::fabs(r - r1) > edges.rows * 0.15;
            if (parallel && farAway) { r2 = r; t2 = t; found = true; break; }
        }
        if (found) std::cout << "霍夫阈值: " << th << "\n";
    }
    if (!found) { std::cerr << "没有找到两条平行长边\n"; return 1; }

    // 换算回原图尺度输出
    std::cout << "长边1: rho=" << r1 / up << "  theta=" << t1 * 180 / CV_PI << "°\n";
    std::cout << "长边2: rho=" << r2 / up << "  theta=" << t2 * 180 / CV_PI << "°\n";
    std::cout << "两边间距约 " << std::fabs(r2 - r1) / up << " px\n";

    cv::Mat canvasBig = big.clone();
    drawPolarLine(canvasBig, r1, t1, 1.0);
    drawPolarLine(canvasBig, r2, t2, 1.0);
    cv::Mat canvas = src.clone();
    drawPolarLine(canvas, r1, t1, 1.0 / up);
    drawPolarLine(canvas, r2, t2, 1.0 / up);

    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "edges.png", edges);
    writeImage(fs::u8path(outDir) / "lines.png", canvas);
    writeImage(fs::u8path(outDir) / "lines_4x.png", canvasBig);
    std::cout << "[保存] " << outDir << "/edges.png, lines.png, lines_4x.png\n";

    if (!headless) {
        cv::imshow("canny", edges);
        cv::imshow("src", canvasBig);
        cv::waitKey(0);
    }
    return 0;
}
