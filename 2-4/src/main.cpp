// 课后作业 2-4 —— 木纹桌面上斜拍的蓝色《实验室安全手册》转正
//
// 难点：木纹明暗与书的明暗重叠，灰度阈值分不开；但书是蓝色、桌面是黄褐色，
//       所以用 HSV 颜色分割。照片是斜拍的（近大远小），要用透视变换而不是单纯旋转。
//
// 思路：
//   1. 转 HSV，inRange 提取蓝色（H 85~130，S/V 有下限）
//   2. 开运算去噪点，大核闭运算把封面中间的白色波浪带连成一整块
//   3. 最大轮廓 -> 凸包 -> approxPolyDP 逐步放宽，直到逼近成 4 边形（4 个角点）
//   4. 角点排序（左上/右上/右下/左下），目标宽高取对边长度最大值
//   5. getPerspectiveTransform + warpPerspective 得到正面的书
//
// 输出：results/mask.png、detect.png、straightened.png、compare.png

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

// 4 个点排序为：左上、右上、右下、左下
static void orderPoints(const std::vector<cv::Point>& in, cv::Point2f out[4]) {
    float minS = 1e9f, maxS = -1e9f, minD = 1e9f, maxD = -1e9f;
    for (const auto& p : in) {
        float s = (float)(p.x + p.y), d = (float)(p.y - p.x);
        if (s < minS) { minS = s; out[0] = p; }
        if (s > maxS) { maxS = s; out[2] = p; }
        if (d < minD) { minD = d; out[1] = p; }
        if (d > maxD) { maxD = d; out[3] = p; }
    }
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::string input = "images/book.jpg", outDir = "results";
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

    // 1) HSV 蓝色分割
    cv::Mat hsv, mask;
    cv::cvtColor(src, hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(85, 60, 60), cv::Scalar(130, 255, 255), mask);

    // 2) 形态学
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN,  cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5)));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(41, 41)));

    // 3) 最大轮廓 -> 凸包 -> 四边形
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) { std::cerr << "没分割出蓝色书体\n"; return 1; }
    size_t best = 0;
    for (size_t i = 1; i < contours.size(); ++i)
        if (cv::contourArea(contours[i]) > cv::contourArea(contours[best])) best = i;
    std::vector<cv::Point> hull, quad;
    cv::convexHull(contours[best], hull);

    double peri = cv::arcLength(hull, true);
    for (double k = 0.01; k < 0.2; k += 0.005) {
        cv::approxPolyDP(hull, quad, k * peri, true);
        if (quad.size() <= 4) break;
    }
    if (quad.size() != 4) {   // 兜底：最小外接矩形
        cv::Point2f b[4];
        cv::minAreaRect(hull).points(b);
        quad.assign(b, b + 4);
        std::cout << "多边形逼近失败，改用最小外接矩形\n";
    }

    cv::Point2f q[4];
    orderPoints(quad, q);
    std::cout << "四个角点(左上,右上,右下,左下): " << q[0] << " " << q[1] << " " << q[2] << " " << q[3] << "\n";

    // 4) 目标尺寸
    float W = (float)std::max(cv::norm(q[1] - q[0]), cv::norm(q[2] - q[3]));
    float H = (float)std::max(cv::norm(q[3] - q[0]), cv::norm(q[2] - q[1]));
    cv::Point2f dstPts[4] = {{0, 0}, {W - 1, 0}, {W - 1, H - 1}, {0, H - 1}};

    // 5) 透视变换
    cv::Mat M = cv::getPerspectiveTransform(q, dstPts);
    cv::Mat straightened;
    cv::warpPerspective(src, straightened, M, cv::Size(cvRound(W), cvRound(H)), cv::INTER_CUBIC);
    std::cout << "转正后尺寸: " << straightened.cols << " x " << straightened.rows << "\n";

    // 检测示意图 + 对比图（左检测 / 右结果，垂直居中）
    cv::Mat detect = src.clone();
    for (int i = 0; i < 4; ++i) {
        cv::line(detect, q[i], q[(i + 1) % 4], cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
        cv::circle(detect, q[i], 6, cv::Scalar(0, 0, 255), -1);
    }
    int Hc = std::max(src.rows, straightened.rows);
    cv::Mat compare(Hc, src.cols + 12 + straightened.cols, CV_8UC3, cv::Scalar(235, 235, 235));
    detect.copyTo(compare(cv::Rect(0, (Hc - src.rows) / 2, src.cols, src.rows)));
    straightened.copyTo(compare(cv::Rect(src.cols + 12, (Hc - straightened.rows) / 2, straightened.cols, straightened.rows)));

    fs::create_directories(fs::u8path(outDir));
    writeImage(fs::u8path(outDir) / "mask.png", mask);
    writeImage(fs::u8path(outDir) / "detect.png", detect);
    writeImage(fs::u8path(outDir) / "straightened.png", straightened);
    writeImage(fs::u8path(outDir) / "compare.png", compare);
    std::cout << "[保存] " << outDir << "/straightened.png, compare.png, detect.png, mask.png\n";

    if (!headless) {
        cv::imshow("detect", detect);
        cv::imshow("straightened", straightened);
        cv::waitKey(0);
    }
    return 0;
}
