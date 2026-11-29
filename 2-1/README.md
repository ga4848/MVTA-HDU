# 课后作业2-1：最小外接矩形框出零件

**类别**：轮廓 / 形状检测（对应老师“练习4”效果）

**步骤**：灰度 → OTSU 二值化 → 闭运算填孔 → 取最大外轮廓 → `minAreaRect` → 画黄色矩形框

**输入**：`images/part.png`
**输出**：`results/rect_4x.png`（结果，放大 4 倍）、`rect.png`、`binary.png`

![结果](results/rect_4x.png)
