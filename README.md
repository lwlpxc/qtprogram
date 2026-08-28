# Qt 餐厅点餐系统

基于 **Qt5 + TCP + SQLite** 的餐厅点餐管理系统，包含 **服务器端**、**管理员后台端**、**顾客点餐端** 三个独立的客户端程序，通过网络实时同步菜单、库存、价格与座位状态。

## 项目架构

系统采用经典的 **C/S 架构**：服务器端负责数据存储与消息广播，管理员端和顾客端作为 TCP 客户端连接服务器。

```
┌─────────────────┐        TCP / 8888         ┌─────────────────┐
│   pro_servernew │◄─────────────────────────►│                 │
│   （管理员后台端）│   登录/菜单/库存/价格/座位   │   pro_client    │
└─────────────────┘                           │  （服务器端）     │
                                              │  数据存储+消息广播 │
┌─────────────────┐        TCP / 8888         │                 │
│   pro_customer  │◄─────────────────────────►│                 │
│   （顾客点餐端） │    点餐/退菜/查询菜单/座位    └─────────────────┘
└─────────────────┘
```

### 三个子项目

| 子项目 | 角色 | 说明 |
| --- | --- | --- |
| [pro_client](./pro_client) | 服务器端 | QTcpServer 监听客户端连接，使用 SQLite（`AccoutPassword.db`）存储账号密码，负责登录/注册校验、菜单与库存广播、座位状态管理 |
| [pro_servernew](./pro_servernew) | 管理员后台端 | 连接服务器，提供登录/注册页面（LogPage）、菜品增删改（添加/下架/改价/改库存）、16 个座位状态管理、订单管理子窗口 |
| [pro_customer](./pro_customer) | 顾客点餐端 | 连接服务器，浏览菜单、选座、下单/退菜。采用模块化 + 工厂模式设计，TCP 通信、订单管理、消息处理等均为独立模块 |

> 三个程序均集成了 `easyInput` 拼音输入法模块（基于 Google 拼音引擎），用于界面上的中文输入。

## 功能特点

- **账号体系**：管理员账号注册、登录，账号密码存于服务器端 SQLite 数据库
- **菜单管理**：管理员可实时新增、删除、改价、改库存菜品，改动即时广播给所有顾客端
- **实时同步**：菜品数量/价格修改采用 **300ms 防抖** 策略，避免滚轮调节时刷屏服务器
- **座位管理**：管理员端 16 个座位一键开/关台，状态实时同步
- **点餐下单**：顾客端浏览菜单、下单、退菜，实时看到最新库存与价格
- **防粘包协议**：所有 TCP 消息以 `\n` 结尾，接收端按换行符逐条解析

## 技术栈

| 技术 | 说明 |
| --- | --- |
| Qt 5 | core / gui / widgets / network / sql 模块 |
| C++11 | CONFIG += c++11 |
| SQLite | 通过 QSQLITE 驱动存储数据（`mySql.cpp`） |
| TCP | QTcpServer / QTcpSocket，默认监听与连接 `192.168.61.143:8888` |
| Google 拼音引擎 | `easyInput` 模块，提供中文输入法支持 |

## 快速开始

### 环境要求

- Qt 5（含 Widgets、Network、SQL 模块），推荐 Qt 5.12 及以上
- 支持 C++11 的编译器（MSVC / MinGW）
- 无需安装 MySQL，数据库为 SQLite 文件，首次运行自动创建

### 编译运行步骤

1. 使用 Qt Creator 分别打开并编译三个工程文件：
   - 服务器端：`pro_client/pro_client.pro`
   - 管理员端：`pro_servernew/pro_servernew.pro`
   - 顾客端：`pro_customer/pro_customer.pro`
2. **先运行服务器端** `pro_client`，程序会在 `192.168.61.143:8888` 开始监听，并自动创建账号数据库 `AccoutPassword.db`
3. 再运行管理员端 `pro_servernew` 与顾客端 `pro_customer`，它们会自动连接服务器
4. 在管理员端注册/登录账号后即可管理菜单与座位

### 修改服务器地址

服务器 IP 与端口目前写死在代码中，可按需修改：

- 服务器端监听地址：[pro_client/mainwindow.cpp](./pro_client/mainwindow.cpp) 中 `tcpServer->listen(...)`
- 管理员端连接地址：[pro_servernew/mainwindow.cpp](./pro_servernew/mainwindow.cpp) 中 `connectToHost(...)`
- 顾客端连接地址：[pro_customer/ModuleFactory.h](./pro_customer/ModuleFactory.h) 中 `ServerConfig` 的默认值

## 通信协议

所有消息均为纯文本，字段以 `|` 分隔，消息末尾带 `\n` 作为结束标志。

### 服务器端 → 客户端

| 指令 | 格式 | 说明 |
| --- | --- | --- |
| 登录成功 | `LOGIN_OK` | 账号密码校验通过 |
| 登录失败 | `LOGIN_FAIL` | 账号或密码错误 |
| 注册成功 | `REG_OK` | 注册成功 |
| 注册失败 | `REG_FAIL\|原因` | 原因：`exists`（已被注册）/ `empty`（为空） |
| 推送菜品 | `MENU_SET\|菜名\|库存\|价格` | 服务器推送一条菜品信息 |
| 菜单结束 | `MENU_LAST` | 菜单数据发送完毕 |
| 库存更新 | `MENU_UPDATE\|菜名\|新库存\|价格` | 实时广播某道菜的库存变化 |
| 座位状态 | `SEAT_STATE\|座位列表` | 座位列表以逗号分隔，如 `1,3,5` |

### 管理员端 → 服务器

| 指令 | 格式 | 说明 |
| --- | --- | --- |
| 登录 | `ADMIN_LOG\|账号\|密码` | 管理员登录 |
| 注册 | `ADMIN_REG\|账号\|密码` | 管理员注册 |
| 切换座位 | `ADMIN_TOGGLE_SEAT\|座位号` | 开台 / 关台切换 |
| 新增菜品 | `ADMIN_ADD_DISH\|菜名\|数量` | 添加新菜品 |
| 下架菜品 | `ADMIN_DEL_DISH\|菜名` | 删除菜品 |
| 修改库存 | `ADMIN_UPDATE_NUMBER\|菜名\|新数量` | 更新菜品库存 |
| 修改价格 | `ADMIN_UPDATE_PRICE\|菜名\|新价格` | 更新菜品价格 |

### 顾客端 → 服务器

| 指令 | 格式 | 说明 |
| --- | --- | --- |
| 请求菜单 | `CUSTOM_GET_MENU` | 获取当前菜单 |
| 请求座位 | `GET_SEAT_INFO` | 获取当前座位状态 |
| 点餐 | `CUSTOM_ADD_ORDER\|菜名` | 下单一道菜 |
| 退菜 | `CUSTOM_DEL_ORDER\|菜名` | 取消一道菜 |

## 目录结构

```
qtprogram
├── pro_client/                  # 服务器端
│   ├── main.cpp                 # 入口，初始化全局数据库
│   ├── mainwindow.cpp           # TCP 服务器、消息分发与广播
│   ├── mySql.h / mySql.cpp      # SQLite 数据库封装（QSQLITE）
│   └── easyInput/               # 拼音输入法模块（Google 拼音引擎）
├── pro_servernew/               # 管理员后台端
│   ├── mainwindow.cpp           # 主界面：菜单管理、座位管理、TCP 连接
│   ├── logpage.cpp              # 登录/注册页面
│   ├── addmenu.cpp              # 订单管理子窗口
│   └── mainwindow.ui            # 主界面布局
├── pro_customer/                # 顾客点餐端
│   ├── TcpClient.cpp            # TCP 通信模块（实现 ITcpClient 接口）
│   ├── OrderManager.cpp         # 订单管理
│   ├── MenuManager.cpp          # 菜单管理
│   ├── OrderMessageHandler.cpp  # 订单消息处理
│   ├── MenuMessageHandler.cpp   # 菜单消息处理
│   ├── ModuleFactory.cpp        # 模块工厂（可配置加载）
│   ├── nowmenu.cpp              # 点餐子窗口
│   └── easyInput/               # 拼音输入法模块
└── README.md
```

## 注意事项

- 数据库采用 SQLite（`QSQLITE` 驱动），虽然文件名是 `mySql.cpp`，但**不需要安装 MySQL**
- 部分旧版源文件（如 `pro_servernew` 下的 `messagemanager.cpp`、`tcpmanager.cpp`）未加入 `.pro` 工程，不参与编译，实际编译内容以各 `.pro` 文件为准
- 服务器 IP 为局域网地址，部署时需将三个程序中的 IP 改为实际服务器地址
