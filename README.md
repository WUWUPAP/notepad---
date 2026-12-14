# Notepad--

Windows 11 x64 极简纯文本记事本。使用 C++20、Win32、RichEdit 和 DWM。程序跟随系统深浅色，只有一个窗口。无设置文件，字体、字号默认值和窗口布局在源码中定义。

## 使用

运行 Notepad--.exe。可在桌面创建指向该文件的快捷方式，在目标路径后追加空格和 `--hotkey`，快捷键设为 Ctrl+Alt+Q。关闭后没有常驻进程，冷启动依赖 Windows 桌面快捷方式。若已有应用占用此组合键，需先释放。

| 操作 | 按键 |
| --- | --- |
| 唤回，400 ms 内双按切换置顶 | Ctrl+Alt+Q |
| 在窗口内切换置顶 | Ctrl+T |
| 全局加粗 | Ctrl+B |
| 调整字号，恢复 12 pt | Ctrl 加 +/- 或滚轮，Ctrl+0 |
| 从文件回到草稿，在草稿中先另存再新建 | Ctrl+N |
| 打开、保存、另存 | Ctrl+O、Ctrl+S、Ctrl+Shift+S |
| 关闭 | Ctrl+W |
| 帮助和字体声明 | F1 |

置顶时顶部显示蓝色短横条。快捷方式触发双按取决于 Explorer 是否及时转发两次请求，仍需实机验证。打开文件请用 Ctrl+O，当前未实现文件关联或拖放。

## 数据

未命名草稿在停止输入 450 ms 后写到 `%LOCALAPPDATA%\NotepadMinus\draft.txt`，正常关闭时再次检查。只有一个草稿，明文存放。草稿另存成功后移除临时副本。已命名文件手动保存，切换和关闭前检查未保存修改。

目前仅支持 32 MiB 以内的 UTF-8 纯文本。新文件使用无 BOM 的 UTF-8 和 CRLF。打开文件时保留 UTF-8 BOM 状态和统一的 LF 或 CRLF 风格，混合换行会被统一。文件通过同目录临时文件写入后替换。字号、字重和置顶状态不会写入文件。

## 构建与验证

使用 Visual Studio 的 x64 Native Tools 命令行，安装 MSVC、Windows SDK、CMake 3.24+ 和 Ninja。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build
ctest --test-dir build --output-on-failure --timeout 10
```

构建产物为 `build/Notepad--.exe`。独立测试使用临时草稿，覆盖中文换行、字重、缩放、选区、文件切换和置顶。测试调用窗口逻辑，不模拟 Explorer 热键。仅需生成应用时在配置命令加 `-DBUILD_TESTING=OFF`。

## 字体

本软件使用 MiSans Regular 和 MiSans Bold 字体，版权归小米科技有限责任公司所有。构建前请阅读并接受[小米官方许可协议](https://hyperos.mi.com/font/download)。首次配置会从小米官网下载 MiSans.zip 并校验 SHA-256，也可以将对应原包放在 build/MiSans.zip。仓库不存放字体文件。构建时嵌入两份原始 TTF，运行时仅在进程内加载，首次使用粗体时加载 Bold。
