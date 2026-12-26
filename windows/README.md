# Windows x64 构建

## 普通使用

两个 Windows 包内容相同。安装版使用 NSIS，默认安装在当前用户的 `%LOCALAPPDATA%\Programs\cqdslight`，创建开始菜单快捷方式，支持系统卸载。免安装版完整解压后运行。设置保存在当前用户的 `HKCU\Software\cqdslight`。两版共用设置，卸载安装版时会清掉这些设置。

## 开发环境

已验证 macOS Apple 芯片上使用 LLVM-MinGW UCRT x64 目标交叉编译。需要 Python 3.12 或更新、CMake、Ninja、NSIS 3、LLVM-MinGW。所有图片库源码已随仓库提供。开发工具只用于编译。

1. 从 [LLVM-MinGW 发布页](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) 获取 `llvm-mingw-20261215-ucrt-macos-universal.tar.xz`。校验方式见 [构建工作流](../.github/workflows/build.yml)。
2. 将解压目录的 bin 放在 PATH 中。确保能运行 `x86_64-w64-mingw32-clang++`、`x86_64-w64-mingw32-objdump`、`cmake`、`ninja` 和 `makensis`。
3. 在仓库根目录运行下列命令。

```sh
python3 windows/build.py --qa
```

脚本校验八个归档、编译依赖、编译应用、检查 PE 导入表并生成安装包和免安装包。只构建正式版时可省略 `--qa`。切换工具链或移动工程目录后请使用干净的构建目录。

| 路径 | 内容 |
| --- | --- |
| windows/dist/cqdslight/ | 应用、两个可替换 DLL、说明和许可 |
| windows/dist/*portable.zip | 免安装压缩包 |
| windows/dist/*setup.exe | 当前用户安装包 |
| windows/build/main/desktop-test.exe | 隐藏窗口的界面及批量测试，只用于隔离测试账户 |

## 命令行

```powershell
.\cqdslight.exe --convert "D:\照片\原片.heic" "D:\照片\手机.jpg" C
.\cqdslight.exe --chart "D:\照片\原片.heic" "D:\照片\对照.jpg"
```

输出路径的父目录必须已经存在，不覆盖现有文件。支持 .jpg、.jpeg 和 .png，对照图只支持 JPEG。档位 A 至 D，默认 C。图形子系统程序在自动化中应等待进程退出，例如 Python 的 subprocess.run。返回 0 表示完成，1 表示参数无效，2 或 3 表示处理失败。

## 组件

C++20 和 Win32/GDI+ 实现窗口和绘图。libjpeg-turbo、libpng、zlib、libwebp、LibTIFF 和 Little CMS 静态链接。libheif.dll 与 libde265.dll 动态链接。底层依赖 Windows 10/11 自带的系统 DLL 和 UCRT。未使用 WIC 商店扩展。请参阅 [第三方说明](../third_party/README.md)。
