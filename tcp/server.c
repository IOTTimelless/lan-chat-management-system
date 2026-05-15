#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <ctype.h>
#include <pthread.h>
#include <time.h>

#define MSG_LOGIN   1
#define MSG_GROUP   2
#define MSG_PRIVATE 3
#define MSG_ONLINE  4
#define MSG_EXIT    5
#define MSG_BANNED  6
#define MSG_UNBANNED  7
#define MSG_REBOOT  8
#define MSG_WRITE  9
#define MSG_READ  10
#define MSG_CMD  11
#define MSG_BACK  12
#define MSG_FILE_BEGIN  13
#define MSG_FILE_DATA  14
#define MSG_FILE_END  15
#define MSG_DIR_BEGIN  16
#define MSG_DIR_END  17
#define MSG_LISTEN  18
#define MSG_UNLISTEN  19
#define MSG_LISTEN_MSG  20
#define MSG_TIP  21
#define BUF_SIZE   1000

struct tcpmsg
{
    int type;
    int admin;
    int size;
    char from[BUF_SIZE];
    char to[BUF_SIZE];
    char name[BUF_SIZE];
    char buf[BUF_SIZE];
};

struct userinfo
{
    int fd;
    char name[BUF_SIZE];
    int banned;
    int listen;
};

struct userinfo newfd[BUF_SIZE];
int tfd;

void save_log(char *who,char *msg)
{
    FILE *fp;
    time_t t;
    char buf[1500];
    fp = fopen("tcp_chat.log","a");
    if(fp == NULL)
        return;
    t = time(NULL);
    sprintf(buf,"[%ld] %s %s\n",t,who,msg);
    fputs(buf,fp);
    fclose(fp);
}

void send_tip(int fd,char *tip)
{
    struct tcpmsg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = MSG_TIP;
    strcpy(msg.from,"server");
    strcpy(msg.buf,tip);
    msg.size = strlen(msg.buf);
    write(fd,&msg,sizeof(msg));
}

int check_admin(int fd,struct tcpmsg *msg)
{
    if(msg->admin == 1)
        return 1;
    send_tip(fd,"这个命令需要管理员，先输入：admin 123456");
    save_log("system","拒绝非管理员指令");
    return 0;
}

int find_name(char *name)
{
    int i;
    for(i = 0;i < BUF_SIZE;i++)
    {
        if(newfd[i].fd > 0 && strcmp(newfd[i].name,name) == 0)
            return i;
    }
    return -1;
}

void send_listen_msg(char *text,int myfd)
{
    int i;
    struct tcpmsg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = MSG_LISTEN_MSG;
    strcpy(msg.from,"listen");
    strcpy(msg.buf,text);
    msg.size = strlen(msg.buf);
    for(i = 0;i < BUF_SIZE;i++)
    {
        if(newfd[i].fd > 0 && newfd[i].listen == 1 && newfd[i].fd != myfd)
            write(newfd[i].fd,&msg,sizeof(msg));
    }
}

void send_to_user(int fd,struct tcpmsg *msg)
{
    int i;
    i = find_name(msg->to);
    if(i < 0)
    {
        send_tip(fd,"目标用户不在线");
        return;
    }
    write(newfd[i].fd,msg,sizeof(*msg));
}

void *thread(void *st)
{
    int fd;
    fd = (int)(long)st;
    int i;
    while(1)
    {
        struct tcpmsg msg;
        int ret;
        ret = read(fd,&msg,sizeof(msg));
        if(ret <= 0)
        {
            if(strlen(newfd[fd].name) > 0)
            {
                printf("%s 退出了\n", newfd[fd].name);
                save_log("logout",newfd[fd].name);
            }
            break;
        }
        if(msg.type == MSG_LOGIN)
        {
            strcpy(newfd[fd].name,msg.from);
            printf("%s上线了\n",newfd[fd].name);
            save_log("login",newfd[fd].name);
            for(int j = 0;j < BUF_SIZE;j++)
            {
                if(newfd[j].fd > 0)
                {
                    struct tcpmsg reply;
                    memset(&reply,0,sizeof(reply));
                    strcpy(reply.buf,msg.from);
                    reply.type = MSG_LOGIN;
                    write(newfd[j].fd,&reply,sizeof(reply));
                }
            }
            send_tip(fd,"输入 help 可以查看命令");
            continue;
        }
        else if(msg.type == MSG_GROUP)
        {
            char tmp[4000];
            if(newfd[fd].banned == 1)
            {
                 send_tip(fd,"你已经被禁言，不能发送消息");
                 continue;
            }

            printf("%s:%s\n", msg.from, msg.buf);
            save_log(msg.from,msg.buf);

            for(i = 0; i < BUF_SIZE; i++)
            {
                if(newfd[i].fd > 0)
                    write(newfd[i].fd, &msg, sizeof(msg));
            }
            sprintf(tmp,"收到%s群聊:%s",msg.from,msg.buf);
            send_listen_msg(tmp,fd);
        }
        else if(msg.type == MSG_ONLINE)
        {
            struct tcpmsg reply;
            memset(&reply,0,sizeof(reply));

            int name_len = 8;
            strcpy(reply.buf,"online:\n");
            reply.type = MSG_ONLINE;
            for(int i = 0;i<BUF_SIZE;i++)
            {
                if(newfd[i].fd > 0)
                {
                    if(name_len > 850)
                        break;
                    sprintf(reply.buf+name_len,"%.80s%s\n",newfd[i].name,newfd[i].banned ? " [禁言]" : "");
                    name_len += strlen(reply.buf+name_len);
                }
            }
           write(fd, &reply, sizeof(reply));

        }
        else if(msg.type == MSG_PRIVATE)
        {
            char tmp[4000];
            if(newfd[fd].banned == 1)
            {
                 send_tip(fd,"你已经被禁言，不能发送消息");
                 continue;
            }
            send_to_user(fd,&msg);
            sprintf(tmp,"%s私聊%s:%s",msg.from,msg.to,msg.buf);
            save_log("private",tmp);
            send_listen_msg(tmp,fd);
        }
        else if(msg.type == MSG_EXIT)
        {
            if(!check_admin(fd,&msg)) continue;
            send_to_user(fd,&msg);
        }
        else if(msg.type == MSG_BANNED)
        {
            if(!check_admin(fd,&msg)) continue;
            i = find_name(msg.to);
            if(i < 0)
            {
                send_tip(fd,"目标用户不在线");
                continue;
            }
            newfd[newfd[i].fd].banned = 1;
            write(newfd[i].fd,&msg,sizeof(msg));
        }
        else if(msg.type == MSG_UNBANNED)
        {
            if(!check_admin(fd,&msg)) continue;
            i = find_name(msg.to);
            if(i < 0)
            {
                send_tip(fd,"目标用户不在线");
                continue;
            }
            newfd[newfd[i].fd].banned = 0;
            write(newfd[i].fd,&msg,sizeof(msg));
        }
        else if(msg.type == MSG_REBOOT || msg.type == MSG_WRITE || msg.type == MSG_READ || msg.type == MSG_CMD)
        {
            if(!check_admin(fd,&msg)) continue;
            send_to_user(fd,&msg);
        }
        else if(msg.type == MSG_LISTEN)
        {
            if(!check_admin(fd,&msg)) continue;
            newfd[fd].listen = 1;
            send_tip(fd,"监听上报已打开");
        }
        else if(msg.type == MSG_UNLISTEN)
        {
            if(!check_admin(fd,&msg)) continue;
            newfd[fd].listen = 0;
            send_tip(fd,"监听上报已关闭");
        }
        else if(msg.type == MSG_BACK || msg.type == MSG_FILE_BEGIN || msg.type == MSG_FILE_DATA ||
                msg.type == MSG_FILE_END || msg.type == MSG_DIR_BEGIN || msg.type == MSG_DIR_END)
        {
            send_to_user(fd,&msg);
        }
    }
    newfd[fd].fd = 0;
    newfd[fd].name[0] = '\0';
    newfd[fd].banned = 0;
    newfd[fd].listen = 0;
    close(fd);
    return NULL;
}
int main()
{
    int tcpfd;
    struct sockaddr_in info;
    tcpfd = socket(AF_INET,SOCK_STREAM,0);
    pthread_t tid;
    if(tcpfd < 0)
    {
        perror("socket");
        return 1;
    }
    int val = 1;
    setsockopt(tcpfd,SOL_SOCKET,SO_REUSEADDR,&val,sizeof(val));
    info.sin_family = AF_INET;
    info.sin_port = htons(8899);
    info.sin_addr.s_addr = 0;
    int ret;
    ret = bind(tcpfd,(struct sockaddr *)&info,sizeof(info));
    if(ret)
    {
        perror("bind");
        return 1;
    }
    listen(tcpfd,5);
    printf("TCP服务器启动，端口8899\n");
    while(1)
    {
         int fd = accept(tcpfd,NULL,NULL);
         if(fd >= BUF_SIZE)
         {
            close(fd);
            continue;
         }
         newfd[fd].fd = fd;
         newfd[fd].name[0] = '\0';
         newfd[fd].banned = 0;
         newfd[fd].listen = 0;
         pthread_create(&tid,NULL,thread,(void *)(long)fd);
    }
    for(int i = 0;i<BUF_SIZE;i++)
    {
        if(newfd[i].fd > 0)
            close(newfd[i].fd);
    }
    close(tcpfd);
    return 0;
}
