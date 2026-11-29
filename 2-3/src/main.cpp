// 课后作业 2-3 —— 白底上倾斜的照片（Lena）转正
//
// 思路：
//   1. 灰度反向阈值（< 235 视为照片），并抹掉图片最外圈的黑色细边框
//   2. 开运算去噪、闭运算填洞，取面积最大的轮廓
//   3. minAreaRect 求最小外接矩形，得到倾斜照片的 4 个角点
//   4. 角点按 左上/右上/右下/左下 排序，向内收几个像素（去掉白色毛边）
//   5. getPerspectiveTransform + warpPerspective 映射成正矩形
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
static void orderPoints(const std::vector<cv::Point2f>& in, cv::Point2f out[4]) {
    float minS = 1e9f, maxS = -1e9f, minD = 1e9f, maxD = -1e9f;
    for (const auto& p : in) {
        float s = p.x + p.y, d = p.y - p.x;
        if (s < minS) { minS = s; out[0] = p; }   // 左上：x+y 最小
        if (s > maxS) { maxS = s; out[2] = p; }   // 右下：x+y 最大
        if (d < minD) { minD = d; out[1] = p; }   // 右上：y-x 最小
        if (d > maxD) { maxD = d; out[3] = p; }   // 左下：y-x 最大
    }
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::string input = "images/photo.png", outDir = "results";
    bool headless = false;
    int inset = 6;   // 角点向内收的像素数（去掉白边和贴着图片边框的黑线）
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--inset" && i + 1 < argc) inset = std::stoi(argv[++i]);
        else if (a == "--headless") headless = true;
        else input = a;
    }

    cv::Mat src = readImage(input);
    if (src.empty()) { std::cerr << "读图失败: " << input << "\n"; return 1; }
    std::cout << "输入图片: " << input << "  (" << src.cols << " x " << src.rows << ")\n";

    // 1) 前景掩膜 + 去掉外圈黑框
    cv::Mat gray, mask;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    cv::threshold(gray, mask, 235, 255, cv::THRESH_BINARY_INV);
    cv::rectangle(mask, cv::Rect(0, 0, mask.cols, mask.rows), cv::Scalar(0), 12);

    // 2) 形态学 + 最大轮廓
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN,  cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5)));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(15, 15)));
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) { std::cerr << "未找到照片区域\n"; return 1; }
    size_t best = 0;
    for (size_t i = 1; i < contours.size(); ++i)
        if (cv::contourArea(contours[i]) > cv::contourArea(contours[best])) best = i;

    // 3) 最小外接矩形 -> 4 个角点
    cv::RotatedRect rr = cv::minAreaRect(contours[best]);
    cv::Point2f box[4];
    rr.points(box);
    cv::Point2f q[4];
    orderPoints(std::vector<cv::Point2f>(box, box + 4), q);

    // 4) 角点向中心收 inset 像素，去掉边缘白色毛边
    for (auto& p : q) {
        cv::Point2f d = rr.center - p;
        p += d * (float)(inset * 1.41421 / cv::norm(d));
    }

    // 5) 透视变换
    float w = (float)cv::norm(q[1] - q[0]);
    float h = (float)cv::norm(q[3] - q[0]);
    cv::Point2f dstPts[4] = {{0, 0}, {w - 1, 0}, {w - 1, h - 1}, {0, h - 1}};
    cv::Mat M = cv::getPerspectiveTransform(q, dstPts);
    cv::Mat straightened;
    cv::warpPerspective(src, straightened, M, cv::Size(cvRound(w), cvRound(h)), cv::INTER_CUBIC, cv::BORDER_REPLICATE);
    std::cout << "倾斜角度: " << rr.angle << "°  转正后尺寸: " << straightened.cols << " x " << straightened.rows << "\n";

    // 检测示意图 + 对比图（左原图 / 右结果）
    cv::Mat detect = src.clone();
    for (int i = 0; i < 4; ++i) cv::line(detect, q[i], q[(i + 1) % 4], cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
    int H = std::max(src.rows, straightened.rows);
    cv::Mat compare(H, src.cols + 12 + straightened.cols, CV_8UC3, cv::Scalar(235, 235, 235));
    detect.copyTo(compare(cv::Rect(0, 0, src.cols, src.rows)));
    straightened.copyTo(compare(cv::Rect(src.cols + 12, 0, straightened.cols, straightened.rows)));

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
