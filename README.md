# SymlinkContextMenu

Windows Explorer 右键菜单扩展：在复制文件或文件夹后，于目标文件夹中提供 **Paste as Symlink**（类似“粘贴快捷方式”）。

## 功能说明

1. 复制一个或多个文件/文件夹（Ctrl+C）。
2. 进入目标文件夹，在空白处或文件夹图标上右键。
3. 选择 **Paste as Symlink**。
4. 程序使用 Windows API `CreateSymbolicLinkW` 创建符号链接（等价于 `mklink` / `mklink /D`）。
5. 若当前用户无创建符号链接权限，会通过 UAC 提升运行 `SymlinkHelper.exe` 完成创建。

> 说明：Windows 10+ 开启“开发者模式”后，普通用户也可创建符号链接；未开启时通常需要管理员权限或 SeCreateSymbolicLinkPrivilege。

## 项目结构

```
src/
  SymlinkContextMenu.dll  核心 Shell Extension
  SymlinkHelper.exe       提权辅助程序
  Install.exe             安装/卸载程序
```

## 编译要求

- Windows 10/11
- [Visual Studio 2022](https://visualstudio.microsoft.com/)（含“使用 C++ 的桌面开发”工作负载）
- CMake 3.20+

## 编译步骤

在 **x64 Native Tools Command Prompt for VS 2022** 或 PowerShell 中执行：

```powershell
cd E:\Projects\SymlinkContextMenu
cmake -S . -B build -A x64
cmake --build build --config Release
```

产物位于：

```
build\Release\SymlinkContextMenu.dll
build\Release\SymlinkHelper.exe
build\Release\Install.exe
```

> 必须使用 **x64**：64 位 Explorer 只能加载 64 位 Shell Extension DLL。

## 安装与卸载

将上述三个文件放在同一目录，以管理员身份运行：

```powershell
.\Install.exe install
```

卸载：

```powershell
.\Install.exe uninstall
```

安装程序会：

1. 复制文件到 `%ProgramFiles%\SymlinkContextMenu\`
2. 注册 COM 组件与 `Directory` / `Directory\Background` 上下文菜单处理器

安装后请**重启资源管理器**（任务管理器 → 重新启动“Windows 资源管理器”）或注销重新登录。

## 手动注册（开发调试）

若不想运行安装程序，可在构建目录以管理员执行：

```powershell
regsvr32 .\SymlinkContextMenu.dll
```

同时确保 `SymlinkHelper.exe` 与 DLL 位于同一目录。

卸载：

```powershell
regsvr32 /u .\SymlinkContextMenu.dll
```

## 使用示例

1. 复制 `D:\Projects\MyApp`
2. 打开 `E:\Links\`，在空白处右键 → **Paste as Symlink**
3. 非管理员账户会弹出 UAC；确认后在 `E:\Links\` 下生成指向 `D:\Projects\MyApp` 的符号链接

## 技术要点

- 实现 `IShellExtInit` + `IContextMenu` COM 接口
- 检测剪贴板 `CF_HDROP` 格式判断是否有已复制文件
- 使用 `CreateSymbolicLinkW`（文件）或带 `SYMBOLIC_LINK_FLAG_DIRECTORY`（目录）
- 非管理员通过 `ShellExecuteEx` + `runas` 启动提权 helper

## 许可证

MIT
