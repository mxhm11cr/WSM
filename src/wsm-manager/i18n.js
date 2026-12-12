"use strict";
// Small, dependency-free UI localization layer for the Release's static WebView UI.
// English remains the source language; Simplified Chinese is selected automatically on zh-* systems.
(() => {
  const zh = {
    "System Apps": "系统应用", "Close System Apps": "关闭系统应用", "System Settings": "系统设置", "Disk Utility": "磁盘工具", "Console": "控制台", "4 apps": "4 个应用", "Default location": "默认位置", "Starting the macOS installer": "正在启动 macOS 安装器", "Preparing the disk": "正在准备虚拟磁盘", "Copying the installer": "正在复制安装文件", "This takes a few minutes": "此步骤需要几分钟", "Your PC can be used normally meanwhile": "期间可以正常使用电脑",
    "Mac apps": "Mac 应用",
    "Checking the runtime…": "正在检查运行环境…",
    "Install app": "安装应用",
    "Settings": "设置",
    "Installed apps": "已安装的应用",
    "Bring your first Mac app": "添加你的第一个 Mac 应用",
    "Drop a": "拖入",
    " or ": "或",
    " here, or double-click one in File Explorer. It lands on your Desktop and in Start, and opens in its own window.": "文件，也可以在文件资源管理器中双击文件。应用会添加到桌面和开始菜单，并在独立窗口中打开。",
    "Choose a file": "选择文件",
    "Drop to install": "拖放以安装",
    "Settings": "设置",
    "Close settings": "关闭设置",
    "Runtime": "运行环境",
    "Sleep": "休眠",
    "Shut down": "关机",
    "Wake": "唤醒",
    "Start with Windows": "随 Windows 启动",
    "Start WSM and its runtime automatically when you sign in.": "登录 Windows 时自动启动 WSM 和运行环境。",
    "Off": "关闭",
    "On": "开启",
    "Mode": "模式",
    "Full compatibility runs every macOS framework. Lightweight is coming later.": "完整兼容模式会运行所有 macOS 框架。轻量模式将在后续版本推出。",
    "Full": "完整",
    "Light": "轻量",
    "Not available yet": "暂不可用",
    "Storage": "存储空间",
    "Free up space": "释放空间",
    "Gives unused space inside macOS back to Windows. Runs the next time no Mac app is open.": "将 macOS 中未使用的空间归还给 Windows。下次没有 Mac 应用运行时执行。",
    "Memory": "内存",
    "macOS account": "macOS 账户",
    "Runtime password": "运行环境密码",
    "Use this password when a Mac app asks for authorization. The runtime must be running to change it.": "Mac 应用请求授权时使用此密码。修改密码前需要先启动运行环境。",
    "Hidden": "已隐藏",
    "Current runtime password": "当前运行环境密码",
    "Show": "显示",
    "Change": "修改",
    "New password": "新密码",
    "Confirm new password": "确认新密码",
    "Use 8–128 standard printable characters.": "请输入 8–128 个可显示字符。",
    "Save password": "保存密码",
    "Apple USB devices": "Apple USB 设备",
    "iPhone and iPad (experimental)": "iPhone 和 iPad（实验性）",
    "A compatible WinUSB driver may be required. Connected devices may be unavailable to Windows.": "可能需要兼容的 WinUSB 驱动。连接后，设备可能无法在 Windows 中使用。",
    "Refresh": "刷新",
    "Files": "文件",
    "Shared folder": "共享文件夹",
    "Files here are available to your Mac apps.": "此处的文件可供 Mac 应用访问。",
    "Open": "打开",
    "Troubleshooting": "故障排除",
    "Diagnostic report": "诊断报告",
    "Collects logs with your user name and file paths removed.": "收集日志并移除用户名和文件路径。",
    "Save": "保存",
    "Repair the runtime": "修复运行环境",
    "Reinstalls the macOS runtime. Files in the shared folder are kept.": "重新安装 macOS 运行环境。共享文件夹中的文件会保留。",
    "Repair": "修复",
    "Drop to install": "拖放以安装",
    "Uninstall": "卸载",
    "Add app": "添加应用",
    "or drop a file": "或拖入文件",
    "Built into macOS · Add": "macOS 内置 · 添加",
    "Ready": "就绪",
    "Waking up…": "正在唤醒…",
    "Going to sleep…": "正在休眠…",
    "Resting · apps open in a few seconds": "休眠中 · 应用将在几秒内打开",
    "Asleep · opening an app wakes it": "已关机 · 打开应用即可唤醒",
    "The runtime stopped unexpectedly.": "运行环境意外停止。",
    "Restart": "重启",
    "The macOS runtime isn't installed yet.": "尚未安装 macOS 运行环境。",
    "Set up now": "立即设置",
    "save a diagnostic report in Settings": "请在“设置”中保存诊断报告",
    "Downloading macOS…": "正在下载 macOS…",
    "Installing the runtime · ": "正在安装运行环境 · ",
    " open": " 个已打开",
    "Opening…": "正在打开…",
    "Apple silicon only": "仅支持 Apple 芯片",
    "Built into macOS": "macOS 内置",
    "Couldn't add ": "无法添加 ",
    "Couldn't install ": "无法安装 ",
    "Another app is being added. One moment.": "正在添加另一个应用，请稍候。",
    "Getting ready": "正在准备",
    "Installing…": "正在安装…",
    "WSM's background service isn't responding. Close and reopen WSM.": "WSM 后台服务无响应。请关闭并重新打开 WSM。",
    "Set up WSM": "设置 WSM",
    "A few minutes now, then Mac apps just open.": "花几分钟完成设置，之后即可直接打开 Mac 应用。",
    "Setup steps": "设置步骤",
    "Welcome": "欢迎",
    "Review": "确认",
    "Install": "安装",
    "macOS runs out of sight. You only ever see your apps.": "macOS 在后台运行，你只需使用自己的应用。",
    "Mac apps, at home on Windows": "让 Mac 应用在 Windows 上运行",
    "WSM quietly adds a macOS runtime to this PC. Install a Mac app once and it opens like any Windows app.": "WSM 会在这台电脑上安装 macOS 运行环境。添加一次 Mac 应用，以后就像 Windows 应用一样打开。",
    "Its own window": "独立窗口",
    "Each app on your desktop, never a Mac screen.": "每个应用都在自己的窗口中运行，无需切换到 Mac 桌面。",
    "Start and taskbar": "开始菜单和任务栏",
    "Desktop icons, Start entries, pin to the taskbar.": "创建桌面图标和开始菜单项，也可固定到任务栏。",
    "Rests when idle": "空闲时休眠",
    "Sleeps when you're done, wakes in seconds.": "使用结束后自动休眠，需要时几秒内唤醒。",
    "Get started": "开始使用",
    "Choose a runtime": "选择运行模式",
    "You can change this later in Settings.": "之后可以在“设置”中更改。",
    "Full compatibility": "完整兼容",
    "Recommended": "推荐",
    "Every macOS framework and service. Runs the widest range of apps. Uses about 5 GB of memory while Mac apps are open.": "支持全部 macOS 框架和服务，可运行更多应用。Mac 应用打开时约占用 5 GB 内存。",
    "Lightweight": "轻量模式",
    "Later": "稍后推出",
    "Starts faster and uses less memory, for apps that need less of macOS.": "启动更快、占用内存更少，适用于对 macOS 依赖较少的应用。",
    "Continue": "继续",
    "Back": "返回",
    "Ready when you are": "准备就绪",
    "Everything needed is already on this PC, so nothing will be downloaded.": "这台电脑已具备所需文件，无需下载。",
    "The runtime is downloaded directly from Apple.": "运行环境将直接从 Apple 下载。",
    "Download": "下载",
    "Nothing": "无需下载",
    "Space needed": "所需空间",
    "About ": "约需 ",
    " on ": "，位置：",
    "Free space": "可用空间",
    "Takes about ": "预计需要约 ",
    " minutes. Keep using your PC meanwhile; keep it plugged in and awake.": " 分钟。期间仍可使用电脑，请保持接通电源并避免休眠。",
    "By selecting Install you agree to Apple's": "选择“安装”即表示你同意 Apple 的",
    "macOS Software License Agreement": "macOS 软件许可协议",
    "WSM downloads macOS directly from Apple and never redistributes it.": "WSM 直接从 Apple 下载 macOS，不会重新分发。",
    "Windows Hypervisor Platform is not available. Turn it on in Windows Features and restart Windows. If it still does not work, check virtualization in BIOS/UEFI and ensure the Windows hypervisor can start.": "Windows Hypervisor Platform 不可用。请在“启用或关闭 Windows 功能”中打开它并重启电脑。如果仍无法使用，请检查 BIOS/UEFI 中的虚拟化设置，并确认 Windows 虚拟机监控程序可以启动。",
    "Check again": "重新检查",
    "Installing the macOS runtime": "正在安装 macOS 运行环境",
    "You can close this window. Installation carries on in the background.": "可以关闭此窗口，安装会在后台继续。",
    "Downloading macOS from Apple": "正在从 Apple 下载 macOS",
    "Starting": "正在启动",
    "Preparing this PC": "正在准备电脑",
    "Getting macOS": "正在获取 macOS",
    "Installing macOS": "正在安装 macOS",
    "First start": "首次启动",
    "Finishing touches": "正在完成设置",
    "Working": "处理中",
    "You're all set": "设置完成",
    "The macOS runtime is ready. Open any .dmg, .pkg or .zip, or drop it on WSM, and it installs with an icon on your Desktop.": "macOS 运行环境已就绪。打开任意 .dmg、.pkg 或 .zip 文件，或将文件拖到 WSM，即可安装并在桌面创建图标。",
    "Open WSM": "打开 WSM",
    "Try again": "重试",
    "Save diagnostic report": "保存诊断报告",
    "Setup stopped.": "设置已停止。",
    "Report saved to ": "报告已保存到 ",
    "Couldn't save the report.": "无法保存报告。",
    "macOS couldn't be prepared. Save a diagnostic report to check what went wrong, then try again.": "macOS 准备失败。请保存诊断报告查看原因，然后重试。",
    "Hide": "隐藏",
    "Password is unavailable.": "密码不可用。",
    "Password updated.": "密码已更新。",
    "Password could not be changed.": "无法修改密码。",
    "Drop files on the WSM window to install them.": "将文件拖到 WSM 窗口即可安装。",
    "Couldn't install the app.": "无法安装此应用。",
    "No Apple USB devices found.": "未找到 Apple USB 设备。",
    "Disconnect": "断开连接",
    "Connect": "连接",
    "Couldn't change USB connection.": "无法更改 USB 连接。",
    "Couldn't list USB devices.": "无法读取 USB 设备列表。",
    "Open WSM Manager to view the runtime password.": "请打开 WSM 管理器查看运行环境密码。",
    "Passwords do not match.": "两次输入的密码不一致。",
    "Open WSM Manager to change the password.": "请打开 WSM 管理器修改密码。",
    "Changing password…": "正在修改密码…",
    "Couldn't shut down the runtime.": "无法关闭运行环境。",
    "Couldn't read startup settings.": "无法读取启动设置。",
    "Couldn't change startup settings.": "无法更改启动设置。",
    "Looking for Apple USB devices…": "正在查找 Apple USB 设备…",
    "USB support is unavailable.": "USB 支持不可用。",
    "Couldn't schedule that. Try again.": "无法安排此操作，请重试。",
    "WSM will free up space the next time no Mac app is open for a few minutes.": "下次没有 Mac 应用运行几分钟后，WSM 将释放磁盘空间。",
    "Mac apps are on a hard disk (": "Mac 应用位于机械硬盘（",
    "), so they'll start slowly. An SSD makes them start in seconds.": "），启动速度会比较慢。使用 SSD 可以在几秒内启动。",
    " was added to your apps.": " 已添加到应用列表。",
    " is installed and opening.": " 已安装，正在打开。",
    "Uninstalled ": "已卸载 ",
    "Add ": "添加 ",
    " to your apps": "到应用列表",
    " couldn't open.": " 无法打开。",
    "Ready · ": "就绪 · ",
    " open": " 个已打开",
    "Couldn't change USB connection.": "无法更改 USB 连接。",
    "Install the app": "安装应用",
    "Language": "语言",
    "English": "English",
    "简体中文": "简体中文",
  };

  const textSource = new WeakMap();
  const textRendered = new WeakMap();
  const attrSource = new WeakMap();
  const attrRendered = new WeakMap();
  const supported = new Set(["en", "zh-CN"]);
  let locale = "en";
  const translate = (value) => {
    if (zh[value]) return zh[value];
    const dynamic = [
      [/^Runtime storage: (.+)$/, "运行环境存储位置：$1"],
      [/^Add (.+) to your apps$/, "添加 $1 到应用列表"],
      [/^(.+) couldn't open\.$/, "$1 无法打开。"],
      [/^Couldn't add (.+)\.$/, "无法添加 $1。"],
      [/^Couldn't install (.+)\.$/, "无法安装 $1。"],
      [/^Uninstalled (.+)\.$/, "已卸载 $1。"],
      [/^(.+) was added to your apps\.$/, "$1 已添加到应用列表。"],
      [/^(.+) is installed and opening\.$/, "$1 已安装，正在打开。"],
      [/^Ready · (\d+) open$/, "就绪 · 已打开 $1 个应用"],
      [/^Installing the runtime · (\d+)%$/, "正在安装运行环境 · $1%"],
      [/^About ([\d.]+\s*(?:GB|MB))$/, "约 $1"],
      [/^Report saved to (.+)$/, "报告已保存到 $1"],
    ];
    for (const [pattern, replacement] of dynamic) if (pattern.test(value)) return value.replace(pattern, replacement);
    return value;
  };

  function localizeText(node) {
    if (node.nodeType !== Node.TEXT_NODE || !node.parentElement) return;
    const current = node.nodeValue;
    if (!textSource.has(node) || textRendered.get(node) !== current) textSource.set(node, current);
    const source = textSource.get(node);
    if (locale === "zh-CN") {
      const leading = source.match(/^\s*/)?.[0] || "";
      const trailing = source.match(/\s*$/)?.[0] || "";
      const body = source.slice(leading.length, source.length - trailing.length);
      const value = leading + translate(body) + trailing;
      textRendered.set(node, value);
      if (node.nodeValue !== value) node.nodeValue = value;
    } else {
      textRendered.set(node, source);
      if (node.nodeValue !== source) node.nodeValue = source;
    }
  }

  function localizeElement(el) {
    if (!(el instanceof Element)) return;
    for (const attr of ["title", "aria-label", "placeholder"]) {
      if (!el.hasAttribute(attr)) continue;
      const current = el.getAttribute(attr);
      let values = attrSource.get(el);
      if (!values) { values = {}; attrSource.set(el, values); }
      let rendered = attrRendered.get(el);
      if (!rendered) { rendered = {}; attrRendered.set(el, rendered); }
      if (!Object.prototype.hasOwnProperty.call(values, attr) || rendered[attr] !== current) values[attr] = current;
      const source = values[attr];
      const value = locale === "zh-CN" ? translate(source) : source;
      rendered[attr] = value;
      if (value !== current) el.setAttribute(attr, value);
    }
  }

  function walk(root) {
    if (root.nodeType === Node.TEXT_NODE) { localizeText(root); return; }
    if (root instanceof Element) localizeElement(root);
    const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
    let node;
    while ((node = walker.nextNode())) localizeText(node);
    if (root instanceof Element) {
      localizeElement(root);
      root.querySelectorAll("*").forEach(localizeElement);
    }
  }

  function setLocale(value) {
    locale = supported.has(value) ? value : "en";
    document.documentElement.lang = locale;
    try { localStorage.setItem("wsm.locale", locale); } catch {}
    walk(document.body);
    document.querySelectorAll(".i18n-language").forEach((select) => { select.value = locale; });
  }

  const selectLocale = () => {
    let saved = "";
    try { saved = localStorage.getItem("wsm.locale") || ""; } catch {}
    return saved || (navigator.language.toLowerCase().startsWith("zh") ? "zh-CN" : "en");
  };

  document.addEventListener("change", (event) => {
    if (event.target.matches?.(".i18n-language")) setLocale(event.target.value);
  });
  const observer = new MutationObserver((records) => {
    for (const record of records) {
      if (record.type === "characterData") localizeText(record.target);
      else for (const node of record.addedNodes) walk(node);
    }
  });
  observer.observe(document.documentElement, { subtree: true, childList: true, characterData: true });
  setLocale(selectLocale());
})();

