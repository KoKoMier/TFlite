#include <algorithm>
#include <bitset>
#include <csignal>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <math.h>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <unistd.h>
#include <vector>
#include "net_ssdLiteFaceImp.hpp"

struct SimpleImage
{
    int width = 0;
    int height = 0;
    int channels = 3; // we only handle RGB
    std::vector<unsigned char> data;
};

static SimpleImage ReadPPM(const std::string &path)
{
    SimpleImage img;
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("无法打开图片文件: " + path);
    }

    std::string magic;
    file >> magic;
    if (magic != "P6")
    {
        throw std::runtime_error("仅支持 PPM P6 格式: " + path);
    }

    // 跳过注释行
    char ch;
    file.get(ch);
    while (file.peek() == '#')
    {
        std::string comment;
        std::getline(file, comment);
    }

    int maxv = 0;
    file >> img.width >> img.height >> maxv;
    file.get(ch); // consume single whitespace
    if (maxv != 255)
    {
        throw std::runtime_error("仅支持 8bit PPM，maxv 应为 255");
    }

    img.data.resize(img.width * img.height * img.channels);
    file.read(reinterpret_cast<char *>(img.data.data()), img.data.size());
    if (!file)
    {
        throw std::runtime_error("读取 PPM 数据失败: " + path);
    }
    return img;
}

static void WritePPM(const std::string &path, const SimpleImage &img)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("无法写入图片文件: " + path);
    }
    file << "P6\n"
         << img.width << " " << img.height << "\n255\n";
    file.write(reinterpret_cast<const char *>(img.data.data()), img.data.size());
    if (!file)
    {
        throw std::runtime_error("写入 PPM 数据失败: " + path);
    }
}

static SimpleImage ResizeNearest(const SimpleImage &src, int newW, int newH)
{
    SimpleImage dst;
    dst.width = newW;
    dst.height = newH;
    dst.channels = src.channels;
    dst.data.resize(newW * newH * src.channels);

    for (int y = 0; y < newH; ++y)
    {
        int srcY = static_cast<int>(y * (float)src.height / newH);
        srcY = std::min(src.height - 1, srcY);
        for (int x = 0; x < newW; ++x)
        {
            int srcX = static_cast<int>(x * (float)src.width / newW);
            srcX = std::min(src.width - 1, srcX);
            for (int c = 0; c < src.channels; ++c)
            {
                dst.data[(y * newW + x) * src.channels + c] =
                    src.data[(srcY * src.width + srcX) * src.channels + c];
            }
        }
    }
    return dst;
}

static void DrawRect(SimpleImage &img, int x0, int y0, int x1, int y1, unsigned char r, unsigned char g, unsigned char b)
{
    x0 = std::max(0, std::min(x0, img.width - 1));
    y0 = std::max(0, std::min(y0, img.height - 1));
    x1 = std::max(0, std::min(x1, img.width - 1));
    y1 = std::max(0, std::min(y1, img.height - 1));
    if (x0 > x1)
        std::swap(x0, x1);
    if (y0 > y1)
        std::swap(y0, y1);

    auto setPixel = [&](int x, int y)
    {
        size_t idx = (y * img.width + x) * img.channels;
        img.data[idx + 0] = r;
        img.data[idx + 1] = g;
        img.data[idx + 2] = b;
    };

    for (int x = x0; x <= x1; ++x)
    {
        setPixel(x, y0);
        setPixel(x, y1);
    }
    for (int y = y0; y <= y1; ++y)
    {
        setPixel(x0, y);
        setPixel(x1, y);
    }
}

int main(int agrc, char **agrv)
{
    ssdNetOptions options;
    ssdNetFaceLiteInf ssdInf("../platform/face_detection_short_range.tflite", options);

    // 读取 PPM（P6）图片，当前示例需提前把 sb.jpg 转成 sb.ppm
    SimpleImage src = ReadPPM("../platform/sb.ppm");
    SimpleImage data = ResizeNearest(src, ssdInf.modelRequire_Width, ssdInf.modelRequire_Height);

    auto infData = ssdInf.pushAndInvoking(data.data.data(), 0.8);
    std::cout << " timeUsed: " << infData.timeUsedMs << " ms\n";

    std::cout << " Detected : ";
    for (auto datas : infData.scores)
    {
        std::cout << (int)(datas * 100.f) << " ";
    }
    std::cout << "\n";

    for (auto datas : infData.positionBox)
    {
        float xmin = std::get<0>(datas) * (float)src.width;
        float ymin = std::get<1>(datas) * (float)src.height;
        float xmax = std::get<2>(datas) * (float)src.width;
        float ymax = std::get<3>(datas) * (float)src.height;
        // 用红色画框
        DrawRect(src, (int)xmin, (int)ymin, (int)xmax, (int)ymax, 255, 0, 0);
        std::cout << " Position: " << xmin << " " << ymin << " " << xmax << " " << ymax << "\n";
    }

    WritePPM("../platform/sbx.ppm", src);
}