# 课后作业2-3：白底倾斜照片转正

**类别**：图像校正（旋转）

**步骤**：灰度反向阈值 → 去掉外圈黑框 → 形态学 → 最大轮廓 → `minAreaRect` 取 4 个角点 → 角点排序并内收 → `warpPerspective`

**输入**：`images/photo.png`
**输出**：`results/straightened.png`（结果）、`compare.png`（对比）、`detect.png`、`mask.png`

![对比](results/compare.png)
