# 使用说明

## TCP

先运行服务端：

```bash
cd tcp
make
./server
```

再运行客户端：

```bash
./client 服务器IP
```

常用命令：

```text
普通文字
to 用户名 内容
online
admin 123456
logout
exit 用户名
banned 用户名
unbanned 用户名
reboot 用户名
write 用户名 文件名 内容
read 用户名 文件名
cmd 用户名 命令
sharefile 用户名 文件名
sharedir 用户名 目录名
listen
unlisten
```

## UDP

编译运行：

```bash
cd udp
make
./udp_chat
```

常用命令：

```text
普通文字
目标IP 内容
online
admin 123456
logout
banned IP
unbanned IP
exit IP
reboot IP
write 文件名 IP
read 文件名 IP
cmd 命令 IP
sharefile 文件名 IP
sharedir 目录名 IP
listen all
unlisten all
```
