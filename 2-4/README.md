# 课后作业2-4：斜拍的书转正

**类别**：图像校正（透视）

**步骤**：HSV 提取蓝色 → 开运算去噪 + 闭运算连通封面 → 最大轮廓 → 凸包 → `approxPolyDP` 逼近成四边形 → 角点排序 → `warpPerspective`

木纹和书的灰度接近，所以按颜色而不是灰度分割；照片有近大远小，所以用透视变换而不是旋转。

**输入**：`images/book.jpg`
**输出**：`results/straightened.png`（结果）、`compare.png`（对比）、`detect.png`、`mask.png`

![对比](results/compare.png)
