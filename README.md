# Notepad--

Windows 11 x64 极简纯文本记事本。使用 C++20、Win32、RichEdit 和 DWM。程序跟随系统深浅色，只有一个窗口。无设置文件，字体、字号默认值和窗口布局在源码中定义。

## 使用

运行 Notepad--.exe 打开编辑器，并按需启动同一个 EXE 的热键进程。关闭窗口后编辑器退出，热键进程仅等待系统消息，不加载 RichEdit 或内置字体。请清除旧桌面快捷方式上绑定的 Ctrl+Alt+Q，避免与 RegisterHotKey 冲突。

要在登录时启用热键，将指向 `Notepad--.exe` 的快捷方式放入当前用户的 `shell:startup`，参数设为 `--keys`。登录时只启动热键进程。使用 `Notepad--.exe --stop-keys` 可退出热键进程，下次手动打开程序时会重新启用。

| 操作 | 按键 |
| --- | --- |
| 打开或唤回，前台再按切换置顶，无时间限制 | Ctrl+Alt+Q |
| 在窗口内切换置顶 | Ctrl+T |
| 选区加粗，未选中时全局加粗 | Ctrl+B |
| 选区或全局调整字号，恢复 16 pt | Ctrl 加 +/- 或滚轮，Ctrl+0 |
| 从文件回到草稿，在草稿中先另存再新建 | Ctrl+N |
| 打开、保存、另存 | Ctrl+O、Ctrl+S、Ctrl+Shift+S |
| 关闭 | Ctrl+W |
| 帮助和字体声明 | F1 |

前台且未最小化时，按 Ctrl+Alt+Q 切换置顶。其他状态只打开或唤回。置顶横条在浅色模式为黑色，深色模式为白色。

默认 16 pt，可调范围 8 至 72 pt。选中一个字或一段文字后，字号和加粗只作用于选区。无选区时修改全文对应属性。Ctrl+V、Shift+Insert 仅粘贴纯文本。局部格式仅在当前编辑会话中有效，草稿和 TXT 都只写入文字。

打开文件请用 Ctrl+O，当前未实现文件关联或拖放。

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

构建产物为 `build/Notepad--.exe`。独立测试使用临时草稿，覆盖中文换行、字重、缩放、选区、文件切换和置顶。测试调用窗口逻辑，不模拟系统热键。仅需生成应用时在配置命令加 `-DBUILD_TESTING=OFF`。

## 字体

本软件使用 MiSans Regular 和 MiSans Bold 字体，版权归小米科技有限责任公司所有。构建前请阅读并接受[小米官方许可协议](https://hyperos.mi.com/font/download)。首次配置会从小米官网下载 MiSans.zip 并校验 SHA-256，也可以将对应原包放在 build/MiSans.zip。仓库不存放字体文件。构建时嵌入两份原始 TTF，若系统已安装 MiSans 常规和粗体则复用，否则在进程内加载 Regular，首次使用粗体时加载 Bold。

## 内存复测

在项目目录用 64 位 Python（含 psutil）运行 `python tools/memory.py`，按地址映射统计 Notepad-- 的驻留页。统计只读取映射信息，不读取文档内容。私有工作集为不可共享的驻留页，可共享页不一定正被其他进程使用。堆、栈和其他私有分配无法按 DLL 准确归属。私有提交量是另一个指标，不能和工作集相加。

如需对照实验，在上述 Ninja 构建环境中运行下列命令。测试会短暂打开并激活窗口，请暂停输入。仅测试程序的 noime 模式会关闭本测试线程输入法，不修改系统默认输入法。

```powershell
cmake --build build --target profile-np
python tools/compare.py rich noime passive edit window
```

本机一次对照结果（MiB，短文本，已安装 MiSans，搜狗输入法环境）。不同控件、焦点和输入法状态的差值是整个进程的变化，不能全部归给单一 DLL。

| 场景 | 工作集 | 私有工作集 |
| --- | ---: | ---: |
| RichEdit，未激活 | 16.77 | 1.99 |
| RichEdit，激活，测试线程关闭输入法 | 17.75 | 2.08 |
| RichEdit，激活，正常输入法 | 61.39 | 25.65 |
| 标准 EDIT，激活，正常输入法 | 56.69 | 24.91 |
| 无编辑控件的普通窗口，激活 | 56.36 | 24.99 |

正常激活的 RichEdit 进程里，搜狗映像页占约 10.48 MiB，私有堆栈等约 23.54 MiB。后者包含应用和组件的动态分配，不能直接据此推断单个组件的完整开销。热键进程 0.2.1 启动时私有工作集约 0.69 MiB，处理热键后约 1.16 MiB。
