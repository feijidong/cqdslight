# cqdslight

让修好的照片在手机上看起来更接近电脑上的效果。导入一张照片，生成四档亮度对照图，在手机上选出最接近的一档，保存为默认值后即可批量导出。

适用于 Windows 10/11 x64 和 Apple 芯片 Mac。中文界面，全程本地处理。可直接使用 Pixelmator Pro、Photoshop、Lightroom 等软件导出的成片。

![Windows 主窗口](docs/windows.png)

## 下载

打开此仓库的 **Releases** 页面，在对应版本的 **Assets** 中选择文件。GitHub 自动生成的 Source code 压缩包供开发者使用。

| 系统 | 选择的文件 | 使用方式 |
| --- | --- | --- |
| Windows 10/11 x64 | `cqdslight-1.0.0-windows-x64-setup.exe` | 双击安装，之后从开始菜单打开 |
| Windows 10/11 x64 免安装 | `cqdslight-1.0.0-windows-x64-portable.zip` | 完整解压，运行文件夹内的 `cqdslight.exe` |
| macOS 15+，Apple 芯片 | `cqdslight-1.0.0-macOS-arm64.zip` | 解压后将应用拖入「应用程序」 |

Windows 两个包都带有完整的图片解码、色彩转换和导出组件。无需安装 HEIF/HEVC 扩展、相机厂商软件、VC++ Redistributable、Python 或 .NET。免安装版请保留程序旁边的两个 DLL。Windows 安装包与程序未进行商业数字签名，macOS 为本地签名且未经 Apple 公证。请从可信来源获取并使用同一版本的 SHA256SUMS.txt 检查文件。

## 第一次使用

1. 从修图软件导出带有色彩配置的成片。先在电脑上打开导出的文件，确认亮度符合预期。
2. 拖入 cqdslight，点击右下角「生成手机对照图」。将原文件传到手机，在系统相册中打开。
3. 尽量让两块屏幕上的白色看起来一样亮，在同一环境光下比较四个版本和电脑原片。选出最接近的一档，按需微调曝光和暗部。
4. 点击「设为我的默认值」。之后可以多选照片，用同一组参数导出当前一张或整批。

| 档位 | 曝光补偿 | 暗部提亮 |
| --- | ---: | ---: |
| A 仅转换 | 0.00 EV | 0 |
| B 轻微 | +0.20 EV | 5 |
| C 标准，初始值 | +0.40 EV | 10 |
| D 加强 | +0.70 EV | 15 |

![同一张照片的 A–D 四档对照](docs/compare.jpg)

拖动预览中的白色分隔线可以对比效果。A 档只转换色彩和动态范围。B 至 D 对线性 RGB 应用增益，接近白色时逐步降低提亮量。软件无法直接测量另一台设备的显示亮度，手机亮度、环境光及社交平台转码仍会影响结果。

## 导出

| 选项 | 行为 |
| --- | --- |
| 源文件夹 | 每张照片保存到各自的原图旁 |
| 在源文件夹下新建文件夹 | 名称可编辑，默认 cqdslight，已有同名文件夹时复用 |
| 自定义位置 | 来自不同文件夹的照片集中保存到指定位置 |

软件会记住上次确认的选项。正式副本加「-手机」后缀，对照图加「-手机对照」。重名时自动编号，不覆盖原片。

![Windows 导出位置](docs/export.png)

## 格式和限制

- 建议输入 RGB JPEG、PNG、静态 WebP、常见 TIFF 或 HEVC 编码的 HEIC/HEIF 主图。先将 RAW 和分层工程导出为成片。多页 TIFF 仅读取第一页。
- 导出为原尺寸 8 位 sRGB SDR。JPEG 质量参数 96%，透明区域填白。PNG 保留透明通道。输出不复制原始 GPS、拍摄参数及 HDR 增益图。单边不超过 65535 像素，总像素不超过 1.6 亿，处理超大图片需要充足内存。
- 「原图」预览显示完成 SDR 解码和 sRGB 转换的未补光图。带增益图的常规 JPEG 使用 SDR 基底。Windows 对带 PQ 或 HLG 标记的常见 HEIC 做高光压缩，macOS 使用系统图像框架。两端的 HDR、高饱和颜色、重采样和编码细节可能不同。
- 首次调试建议先在系统相册中查看原文件。如果只在某一款社交应用内偏暗，可比较转发前后的照片。

| 操作 | Windows | macOS |
| --- | --- | --- |
| 导入照片 | Ctrl+O | ⌘O |
| 生成对照图 | Ctrl+K | ⌘K |
| 切换预览 | Ctrl+B | ⌘B |
| 导出 | Ctrl+E | ⌘E |

[macOS 截图](docs/macos.jpg) · [Windows 构建](windows/README.md) · [macOS 使用与构建](macos/README.md) · [测试说明](docs/TESTING.md) · [版本记录](CHANGELOG.md)

## 开发和许可

[GitHub Actions](.github/workflows/build.yml) 支持手动运行、拉取请求和 v 开头的版本标签。工作流会生成 cqdslight-packages 构建产物并在 Windows 运行测试。发布前请检查测试结果。工作流不会自动创建公开 Release。

[第三方声明](third_party/NOTICE.txt) · [依赖来源](third_party/README.md) · [SHA-256](third_party/SHA256SUMS)

This software is based in part on the work of the Independent JPEG Group.

第三方代码和示例照片遵循各自许可。cqdslight 自有代码暂未指定开源许可证。
