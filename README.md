# LAN Chat Management System

基于 TCP 和 UDP Socket 的局域网通讯管理系统，使用 C 语言实现。项目主要用于练习 Linux 网络编程、多线程收发、文件 I/O 和简单应用层协议设计。

## 目录

```text
.
├── tcp
│   ├── server.c
│   ├── client.c
│   └── Makefile
├── udp
│   ├── udp_chat.c
│   └── Makefile
├── docs
│   └── usage.md
├── Makefile
└── README.md
```

## 功能

- 群聊和私聊
- 在线用户或在线主机查询
- 管理员命令：禁言、解除禁言、踢出/退出、远程重启
- 远程写文件、远程读文件
- 远程执行命令
- 文件分享和目录分享
- 聊天日志保存
- 简单监听上报

## 编译

在 Linux 或 WSL 下运行：

```bash
make
```

单独编译 TCP：

```bash
cd tcp
make
```

单独编译 UDP：

```bash
cd udp
make
```

## 运行

TCP 需要先启动服务端：

```bash
cd tcp
./server
```

再启动客户端：

```bash
./client 服务器IP
```

如果不写服务器 IP，客户端默认连接源码里的 `172.30.8.50`。

UDP 直接运行一个程序即可：

```bash
cd udp
./udp_chat
```

UDP 默认端口是 `6677`，广播地址在源码中写成了 `172.30.8.255`。如果不是这个网段，需要改成自己局域网的广播地址。

## 管理员

程序内输入：

```text
admin 123456
```

退出管理员：

```text
logout
```

命令用法可以在程序中输入：

```text
help
```
