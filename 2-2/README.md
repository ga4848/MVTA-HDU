# 课后作业2-2：霍夫直线检测零件两条长边

**类别**：边缘 / 直线检测（对应老师“练习3”效果）

**步骤**：放大 4 倍 → 灰度 + 高斯平滑 → Canny → `HoughLines`（阈值由高到低）→ 取两条“平行且相距足够远”的直线 → 延长画黄线

**输入**：`images/part.png`
**输出**：`results/edges.png`（Canny 边缘）、`lines_4x.png`（结果）、`lines.png`

![边缘](results/edges.png) ![结果](results/lines_4x.png)
