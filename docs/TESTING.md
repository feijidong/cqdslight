# 验证记录

## 1.0.0 本地验证

在 Apple 芯片 Mac 上从干净目录交叉编译 Windows x64。使用 CrossOver 的隔离 Windows 环境检查交付物。没有在实体 Windows 电脑上实测，也没有运行远程 GitHub Actions。

- 安装版和免安装版分别完成 13 次转换。包含普通 HEIC、PQ HDR HEIC、带 HDR 增益图的 JPEG、普通及带旋转标记的 JPEG、Display P3 TIFF、透明 PNG 和 WebP，另有 A–D 四档 JPEG 及手机对照图。
- 安装版执行了静默安装、目录内容比对、转换和静默卸载。两个包的应用、解码 DLL、使用说明及第三方文件相同。
- 使用桌面测试程序创建 Win32 窗口并运行内置示例加载、档位切换、批量导出、同名处理、三种目录和对照图测试。文档中的 Windows 图片由该测试渲染。
- 检查图像方向、尺寸、PNG 透明度、JPEG ICC、PNG sRGB、档位差异、拒绝覆盖和损坏输入。PE 依赖检查覆盖主程序和两个 DLL。
- macOS 源码通过本地构建、签名校验与 `macos/test.sh` 回归测试。

## 在 Windows 复验

在干净的 Windows 10/11 x64 环境中，不安装额外图片扩展，解压免安装 ZIP。开发者测试使用 Python 标准库，正常使用软件无需 Python。

```powershell
python tests/smoke.py C:\portable\cqdslight\cqdslight.exe
```

分别检查安装版和免安装版。建议在真实显示器上试用拖放、缩放比例切换、文件夹选择器和批量停止。用手机查看对照图时保留原文件，避免转码。

[Windows CI 任务](../.github/workflows/build.yml) 在 Windows Server 2022 运行安装、卸载、两种包的转换及桌面测试。桌面测试会写当前测试账户的应用设置，请在隔离环境执行。临时测试目录必须不存在。
