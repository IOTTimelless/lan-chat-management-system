#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <arpa/inet.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

/*
    1：私聊消息
    2：广播消息
    3：查询在线
    4：回复在线
    5：退出
    6：禁言
    7：解除禁言
    8：重启
    9：远程写文件
    10：远程读文件
    11：远程执行命令
    12：返回文件内容/命令结果
    13：分享文件开始
    14：分享文件内容
    15：分享文件结束
    16：分享目录开始
    17：分享目录结束
    18：打开监听上报
    19：关闭监听上报
    20：监听消息
*/

struct sockaddr_in dinfo;
socklen_t len;
int udpfd;
int banned = 0;//没禁言0 禁言1
int is_admin = 0;//普通用户0 管理员1
int listen_mode = 0;//监听上报关闭0 打开1
char listen_ip[100] = {0};
struct udpmsg
{
    int type;
    int admin;
    int size;
    char name[300];
    char buf[900];
};

void print_help()
{
    printf("\n");
    printf("常用命令:\n");
    printf("  直接输入文字                  局域网广播\n");
    printf("  目标IP 内容                   私聊\n");
    printf("  online                        查询在线主机\n");
    printf("  help                          查看帮助\n");
    printf("管理员:\n");
    printf("  admin 123456                  进入管理员\n");
    printf("  logout                        退出管理员\n");
    printf("  banned IP / unbanned IP       禁言或解除禁言\n");
    printf("  exit IP                       让目标退出\n");
    printf("  reboot IP                     让目标重启\n");
    printf("  write 文件名 IP               远程写文件\n");
    printf("  read 文件名 IP                远程读文件\n");
    printf("  cmd 命令 IP                   远程执行命令\n");
    printf("  sharefile 文件名 IP           分享文件\n");
    printf("  sharedir 目录名 IP            分享目录\n");
    printf("  listen all|IP / unlisten all|IP 监听上报\n");
}

void prompt()
{
    printf("\nudp%s> ", is_admin ? "(admin)" : "");
    fflush(stdout);
}

void save_log(char *who,char *msg)
{
    FILE *fp;
    time_t t;
    char buf[1200];
    fp = fopen("chat.log","a");
    if(fp == NULL)
        return;
    t = time(NULL);
    sprintf(buf,"[%ld] %s %s\n",t,who,msg);
    fputs(buf,fp);
    fclose(fp);
}

int check_admin(struct udpmsg *msg)
{
    if(msg->admin == 1)
        return 1;
    printf("收到非管理员指令，已经拒绝\n");
    save_log("system","拒绝非管理员指令");
    return 0;
}

void send_text(int sock,struct sockaddr_in *to,socklen_t to_len,char *text)
{
    struct udpmsg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = 12;
    msg.size = strlen(text);
    strcpy(msg.buf,text);
    sendto(sock,&msg,sizeof(msg),0,(struct sockaddr *)to,to_len);
}

void send_listen_msg(int sock,char *text)
{
    struct udpmsg msg;
    struct sockaddr_in to;
    if(listen_mode == 0)
        return;
    if(strlen(listen_ip) == 0)
        return;

    memset(&msg,0,sizeof(msg));
    msg.type = 20;
    strcpy(msg.buf,text);
    msg.size = strlen(msg.buf);

    memset(&to,0,sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(6677);
    to.sin_addr.s_addr = inet_addr(listen_ip);
    sendto(sock,&msg,sizeof(msg),0,(struct sockaddr *)&to,sizeof(to));
}

void send_file_data(int sock,char *filename,char *savename,struct sockaddr_in *to,socklen_t to_len)
{
    int fd,n;
    struct udpmsg msg;

    fd = open(filename,O_RDONLY);
    if(fd < 0)
    {
        perror("open");
        return;
    }

    memset(&msg,0,sizeof(msg));
    msg.type = 13;
    strcpy(msg.name,savename);
    sendto(sock,&msg,sizeof(msg),0,(struct sockaddr *)to,to_len);

    while((n = read(fd,msg.buf,sizeof(msg.buf))) > 0)
    {
        msg.type = 14;
        msg.size = n;
        strcpy(msg.name,savename);
        sendto(sock,&msg,sizeof(msg),0,(struct sockaddr *)to,to_len);
        memset(msg.buf,0,sizeof(msg.buf));
        usleep(10000);
    }

    memset(&msg,0,sizeof(msg));
    msg.type = 15;
    strcpy(msg.name,savename);
    sendto(sock,&msg,sizeof(msg),0,(struct sockaddr *)to,to_len);
    close(fd);
}

void send_dir_data(int sock,char *dirname,char *path,struct sockaddr_in *to,socklen_t to_len)
{
    DIR *dir;
    struct dirent *dirp;
    struct stat st;
    char full[300];
    char save[300];

    dir = opendir(path);
    if(dir == NULL)
    {
        perror("opendir");
        return;
    }

    while((dirp = readdir(dir)) != NULL)
    {
        if(strcmp(dirp->d_name,".") == 0 || strcmp(dirp->d_name,"..") == 0)
            continue;

        sprintf(full,"%s/%s",path,dirp->d_name);
        sprintf(save,"%s/%s",dirname,dirp->d_name);

        if(stat(full,&st) < 0)
            continue;

        if(S_ISDIR(st.st_mode))
        {
            send_dir_data(sock,save,full,to,to_len);
        }
        else if(S_ISREG(st.st_mode))
        {
            send_file_data(sock,full,save,to,to_len);
        }
    }

    closedir(dir);
}

void make_dir(char *path)
{
    char tmp[300];
    int i;
    strcpy(tmp,path);
    for(i = 1;tmp[i];i++)
    {
        if(tmp[i] == '/')
        {
            tmp[i] = '\0';
            mkdir(tmp,0777);
            tmp[i] = '/';
        }
    }
}

void *thread(void *st)
{
    int sock = *(int*)st;
    struct udpmsg recv_msg;
    struct sockaddr_in from;
    int fd;
    FILE* fp;
    while(1)
    {
        socklen_t from_len = sizeof(from);
        int recv_len = recvfrom(sock, &recv_msg, sizeof(recv_msg), 0,
                                (struct sockaddr *)&from, &from_len);
        if(recv_len < 0) continue;

        switch(recv_msg.type)
        {
            
            case 1: case 2:
            {
                char ipbuf[100];
                char logbuf[1200];
                strcpy(ipbuf,inet_ntoa(from.sin_addr));
                printf("接收 %s 发送的: %s\n", ipbuf, recv_msg.buf);
                save_log(ipbuf,recv_msg.buf);
                if(recv_msg.type == 1 || recv_msg.type == 2)
                {
                    if(recv_msg.type == 1)
                        sprintf(logbuf,"收到%s私聊:%s",ipbuf,recv_msg.buf);
                    else
                        sprintf(logbuf,"收到%s广播:%s",ipbuf,recv_msg.buf);
                    send_listen_msg(sock,logbuf);
                }
                break;
            }
            case 3: {
                struct udpmsg reply;
                memset(&reply,0,sizeof(reply));
                reply.type = 4;
                strcpy(reply.buf, inet_ntoa(from.sin_addr));
                sendto(sock, &reply, sizeof(reply), 0, (struct sockaddr *)&from, from_len);
                break;
            }
            case 4:
                printf("在线IP：%s\n", inet_ntoa(from.sin_addr));
                break;
            case 5:
                if(!check_admin(&recv_msg)) break;
                printf("收到退出指令，程序已关闭\n");
                save_log("system","收到退出指令");
                exit(0); 
                break;
            case 6:
                if(!check_admin(&recv_msg)) break;
                banned = 1;
                printf("收到禁言指令，不能发送消息\n");
                save_log("system","收到禁言指令");
                break;
            case 7:
                if(!check_admin(&recv_msg)) break;
                banned = 0;
                printf("收到解禁言指令，可以发送消息\n");
                save_log("system","收到解禁言指令");
                break;
           case 8:
                if(!check_admin(&recv_msg)) break;
                printf("收到重启指令，即将重启\n");
                save_log("system","收到重启指令");
                system("reboot");
                exit(0);
                break;
           case 9:
                if(!check_admin(&recv_msg)) break;
                fd = open(recv_msg.buf,O_CREAT|O_WRONLY|O_TRUNC,0666);
                if(fd < 0)
                {
                    perror("open");
                    break;
                }
                 write(fd,"hello",6);
                 printf("%s文件已写入\n",recv_msg.buf);
                 close(fd);
                 break;
           case 10: {
                int n;
                struct udpmsg reply_msg;
                if(!check_admin(&recv_msg)) break;
                fd = open(recv_msg.buf,O_RDONLY);
                if(fd < 0)
                {
                    perror("open");
                    send_text(sock,&from,from_len,"open file error\n");
                    break;
                }

                memset(&reply_msg,0,sizeof(reply_msg));
                reply_msg.type = 12;
                printf("正在把%s的内容发给对方\n",recv_msg.buf);
                while((n = read(fd,reply_msg.buf,sizeof(reply_msg.buf))) > 0)
                {
                    reply_msg.size = n;
                    sendto(sock, &reply_msg, sizeof(reply_msg), 0, (struct sockaddr *)&from, from_len);
                    memset(reply_msg.buf,0,sizeof(reply_msg.buf));
                    reply_msg.type = 12;
                }
                close(fd);
                
                break;
           }
         case 11: {
                struct udpmsg reply_msg;
                int pfd,n;
                if(!check_admin(&recv_msg)) break;
                fp = popen(recv_msg.buf,"r");
                if(fp == NULL)
                {
                    perror("popen");
                    break;
                }
                memset(&reply_msg,0,sizeof(reply_msg));
                reply_msg.type = 12;
                pfd = fileno(fp);
                while((n = read(pfd,reply_msg.buf,sizeof(reply_msg.buf))) > 0)
                {
                    reply_msg.size = n;
                    sendto(sock, &reply_msg, sizeof(reply_msg), 0, (struct sockaddr *)&from, from_len);
                    memset(reply_msg.buf,0,sizeof(reply_msg.buf));
                    reply_msg.type = 12;
                }
                pclose(fp);
                     
                break;
         }
          case 12:
                fwrite(recv_msg.buf,1,recv_msg.size,stdout);
                fflush(stdout);
                break;
          case 13:
                make_dir(recv_msg.name);
                fd = open(recv_msg.name,O_CREAT|O_WRONLY|O_TRUNC,0666);
                if(fd < 0)
                {
                    perror("open");
                    break;
                }
                close(fd);
                printf("开始接收文件:%s\n",recv_msg.name);
                break;
          case 14:
                make_dir(recv_msg.name);
                fd = open(recv_msg.name,O_CREAT|O_WRONLY|O_APPEND,0666);
                if(fd < 0)
                {
                    perror("open");
                    break;
                }
                write(fd,recv_msg.buf,recv_msg.size);
                close(fd);
                break;
          case 15:
                printf("文件%s接收完成\n",recv_msg.name);
                save_log("system","收到分享文件");
                break;
          case 16:
                mkdir(recv_msg.name,0777);
                printf("开始接收目录:%s\n",recv_msg.name);
                break;
          case 17:
                printf("目录%s接收完成\n",recv_msg.name);
                save_log("system","收到分享目录");
                break;
          case 18:
                if(!check_admin(&recv_msg)) break;
                listen_mode = 1;
                strcpy(listen_ip,inet_ntoa(from.sin_addr));
                printf("监听上报已打开，上报给:%s\n",listen_ip);
                save_log("system","打开监听上报");
                break;
          case 19:
                if(!check_admin(&recv_msg)) break;
                listen_mode = 0;
                memset(listen_ip,0,sizeof(listen_ip));
                printf("监听上报已关闭\n");
                save_log("system","关闭监听上报");
                break;
          case 20:
                printf("[监听] %s\n",recv_msg.buf);
                save_log("listen",recv_msg.buf);
                break;
 
        }
    }
    return NULL;
}

int main()
{
    udpfd = socket(AF_INET,SOCK_DGRAM,0);
    if(udpfd < 0)
    {
        perror("socket");
        return -1;
    }
    int val = 1;
    struct sockaddr_in info;
    info.sin_family = AF_INET;
    info.sin_port = htons(6677);
    info.sin_addr.s_addr = INADDR_ANY;

    setsockopt(udpfd,SOL_SOCKET,SO_BROADCAST,&val,sizeof(val));
    setsockopt(udpfd,SOL_SOCKET,SO_REUSEADDR,&val,sizeof(val));
    if(bind(udpfd,(struct sockaddr*)&info,sizeof(info)) < 0)
    {
        perror("bind");
        return -1;
    }

    dinfo.sin_family = AF_INET;
    dinfo.sin_port = htons(6677);
    dinfo.sin_addr.s_addr = inet_addr("172.30.8.255");
    len = sizeof(dinfo);

    pthread_t tid;
    pthread_create(&tid, NULL, thread, &udpfd);

    printf("UDP聊天程序已启动，端口:6677，广播地址:172.30.8.255\n");
    print_help();
    prompt();

    char buf[10000];
    char ip[100] = {0};
    while(1)
    {
        fgets(buf, sizeof(buf), stdin);
        buf[strcspn(buf,"\n")] = '\0';
        struct udpmsg gets_buf;
        memset(&gets_buf, 0, sizeof(gets_buf));

        char cmd[100] = {0};
        char arg1[100] = {0};
        char arg2[100] = {0};
        int argc = sscanf(buf, "%99s %99s %99s", cmd, arg1, arg2);

        if(argc >= 2)
        {
            if(strcmp(cmd,"exit") == 0)
                gets_buf.type = 5;
            else if(strcmp(cmd,"banned") == 0)
                gets_buf.type = 6;
            else if(strcmp(cmd,"unbanned") == 0)
                gets_buf.type = 7;
            else if(strcmp(cmd,"reboot") == 0)
                gets_buf.type = 8;
            else if(strcmp(cmd,"write") == 0)
                gets_buf.type = 9;
            else if(strcmp(cmd,"read") == 0)
                gets_buf.type = 10;
            else if(strcmp(cmd,"cmd") == 0)
                gets_buf.type = 11;
            else if(strcmp(cmd,"sharefile") == 0)
                gets_buf.type = 13;
            else if(strcmp(cmd,"sharedir") == 0)
                gets_buf.type = 16;
            else if(strcmp(cmd,"listen") == 0)
                gets_buf.type = 18;
            else if(strcmp(cmd,"unlisten") == 0)
                gets_buf.type = 19;
            else if(strcmp(cmd,"admin") == 0)
            {
                if(strcmp(arg1,"123456") == 0)
                {
                    is_admin = 1;
                    printf("已经切换为管理员\n");
                    prompt();
                }
                else
                {
                    printf("管理员密码错误\n");
                    prompt();
                }
                continue;
            }
            else
            {
                gets_buf.type = 1;
            }
            if(gets_buf.type == 1)
            {
                sscanf(buf, "%99s %99[^\n]", ip, gets_buf.buf);
            }
            else if(gets_buf.type == 11)
            {
                char *p;
                p = strrchr(buf,' ');
                if(p == NULL || p <= buf + 4)
                {
                    printf("use: cmd 命令 ip\n");
                    continue;
                }
                strcpy(ip,p+1);
                *p = '\0';
                strcpy(gets_buf.buf,buf+4);
            }
            else if(gets_buf.type == 10 || gets_buf.type == 9)
            {
                if(argc < 3)
                {
                    printf("use: write filename ip 或 read filename ip\n");
                    continue;
                }
                strcpy(ip, arg2);
                strcpy(gets_buf.buf, arg1);
            }
            else if(gets_buf.type == 13 || gets_buf.type == 16)
            {
                if(argc < 3)
                {
                    printf("use: sharefile filename ip 或 sharedir dirname ip\n");
                    continue;
                }
                strcpy(ip,arg2);
                strcpy(gets_buf.buf,arg1);
            }
            else if(gets_buf.type == 18 || gets_buf.type == 19)
            {
                if(strcmp(arg1,"all") == 0)
                    strcpy(ip,"172.30.8.255");
                else
                    strcpy(ip,arg1);
                strcpy(gets_buf.buf,arg1);
            }
            else
            {
                strcpy(ip, arg1);
                strcpy(gets_buf.buf, arg1);
            }
        }
        else
        {
            if(strcmp(buf,"online") == 0)
                gets_buf.type = 3;
            else if(strcmp(buf,"help") == 0)
            {
                print_help();
                prompt();
                continue;
            }
            else if(strcmp(buf,"logout") == 0)
            {
                is_admin = 0;
                printf("已经退出管理员\n");
                prompt();
                continue;
            }
            else
            {
                gets_buf.type = 2;
                strcpy(gets_buf.buf, buf);
            }
        }

        gets_buf.admin = is_admin;

        switch(gets_buf.type)
        {
            case 1:case 5:case 6:case 7: case 8:case 9:case 10:case 11:case 13:case 16:case 18:case 19:
                dinfo.sin_addr.s_addr = inet_addr(ip);
                break;
            case 2: case 3:
            dinfo.sin_addr.s_addr = inet_addr("172.30.8.255");
                break;
        }

        if(gets_buf.type == 13)
        {
            send_file_data(udpfd,gets_buf.buf,gets_buf.buf,&dinfo,sizeof(dinfo));
            save_log("me","分享文件");
            continue;
        }
        if(gets_buf.type == 16)
        {
            struct udpmsg tmp;
            memset(&tmp,0,sizeof(tmp));
            tmp.type = 16;
            strcpy(tmp.name,gets_buf.buf);
            sendto(udpfd,&tmp,sizeof(tmp),0,(struct sockaddr *)&dinfo,sizeof(dinfo));
            send_dir_data(udpfd,gets_buf.buf,gets_buf.buf,&dinfo,sizeof(dinfo));
            memset(&tmp,0,sizeof(tmp));
            tmp.type = 17;
            strcpy(tmp.name,gets_buf.buf);
            sendto(udpfd,&tmp,sizeof(tmp),0,(struct sockaddr *)&dinfo,sizeof(dinfo));
            save_log("me","分享目录");
            continue;
        }

        if(((gets_buf.type >= 5 && gets_buf.type <= 11) || gets_buf.type == 18 || gets_buf.type == 19) && is_admin == 0)
        {
            printf("这个命令需要管理员，先输入：admin 123456\n");
            prompt();
            continue;
        }

        if(!banned || gets_buf.type == 6 || gets_buf.type == 7)
        {
            sendto(udpfd, &gets_buf, sizeof(gets_buf), 0, (struct sockaddr *)&dinfo, sizeof(dinfo));
            if(gets_buf.type == 1 || gets_buf.type == 2)
            {
                save_log("me",gets_buf.buf);
                if(gets_buf.type == 1 || gets_buf.type == 2)
                {
                    char tmp[1200];
                    if(gets_buf.type == 1)
                        sprintf(tmp,"发送给%s私聊:%s",ip,gets_buf.buf);
                    else
                        sprintf(tmp,"发送广播:%s",gets_buf.buf);
                    send_listen_msg(udpfd,tmp);
                }
            }
        }
        else
        {
            printf("你已经被禁言，不能发送消息\n");
        }
        prompt();
    }
    return 0;
}
