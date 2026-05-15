#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <pthread.h>
#include <stdlib.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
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

int tfd;
int is_admin = 0;
char name[BUF_SIZE];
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

void save_log(char *who,char *msg)
{
    FILE *fp;
    time_t t;
    char buf[1500];
    fp = fopen("tcp_client.log","a");
    if(fp == NULL)
        return;
    t = time(NULL);
    sprintf(buf,"[%ld] %s %s\n",t,who,msg);
    fputs(buf,fp);
    fclose(fp);
}

void help()
{
    printf("\n");
    printf("命令:\n");
    printf("  普通文字                 群聊\n");
    printf("  to 用户名 内容           私聊\n");
    printf("  online                   查看在线用户\n");
    printf("  admin 123456             进入管理员\n");
    printf("  logout                   退出管理员\n");
    printf("  exit 用户名              踢出用户\n");
    printf("  banned 用户名            禁言\n");
    printf("  unbanned 用户名          解禁\n");
    printf("  reboot 用户名            重启\n");
    printf("  write 用户名 文件名 内容  远程写文件\n");
    printf("  read 用户名 文件名        远程读文件\n");
    printf("  cmd 用户名 命令           远程执行命令\n");
    printf("  sharefile 用户名 文件名   分享文件\n");
    printf("  sharedir 用户名 目录名    分享目录\n");
    printf("  listen / unlisten        打开或关闭监听上报\n");
}

void show()
{
    printf("\n%s%s> ",name,is_admin ? "(admin)" : "");
    fflush(stdout);
}

void make_dir(char *path)
{
    char tmp[BUF_SIZE];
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

void send_back(char *to,char *buf,int size)
{
    struct tcpmsg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = MSG_BACK;
    msg.admin = is_admin;
    strcpy(msg.from,name);
    strcpy(msg.to,to);
    if(size < 0)
        size = strlen(buf);
    msg.size = size;
    memcpy(msg.buf,buf,size);
    write(tfd,&msg,sizeof(msg));
}

void send_file_data(char *to,char *filename,char *savename)
{
    int fd,n;
    struct tcpmsg msg;
    fd = open(filename,O_RDONLY);
    if(fd < 0)
    {
        perror("open");
        return;
    }

    memset(&msg,0,sizeof(msg));
    msg.type = MSG_FILE_BEGIN;
    msg.admin = is_admin;
    strcpy(msg.from,name);
    strcpy(msg.to,to);
    strcpy(msg.name,savename);
    write(tfd,&msg,sizeof(msg));

    while((n = read(fd,msg.buf,sizeof(msg.buf))) > 0)
    {
        msg.type = MSG_FILE_DATA;
        msg.size = n;
        strcpy(msg.from,name);
        strcpy(msg.to,to);
        strcpy(msg.name,savename);
        write(tfd,&msg,sizeof(msg));
        memset(msg.buf,0,sizeof(msg.buf));
    }

    memset(&msg,0,sizeof(msg));
    msg.type = MSG_FILE_END;
    msg.admin = is_admin;
    strcpy(msg.from,name);
    strcpy(msg.to,to);
    strcpy(msg.name,savename);
    write(tfd,&msg,sizeof(msg));
    close(fd);
    printf("文件%s发送完成\n",filename);
}

void send_dir_data(char *to,char *dirname,char *path)
{
    DIR *dir;
    struct dirent *dirp;
    struct stat st;
    char full[BUF_SIZE];
    char save[BUF_SIZE];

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
            send_dir_data(to,save,full);
        else if(S_ISREG(st.st_mode))
            send_file_data(to,full,save);
    }
    closedir(dir);
}

void *thread(void *st)
{
    int fd;
    struct tcpmsg msg;
    fd = *(int*)st;
    while(1)
    {
        int ret = read(fd, &msg, sizeof(msg));
        if(ret <= 0)
        {
            printf("服务器关闭\n");
            break;
        }

        if(msg.type == MSG_ONLINE)
        {
             printf("\n%s", msg.buf);
        }
        else if(msg.type == MSG_PRIVATE)
        {
            printf("\n[私聊]%s:%s\n",msg.from,msg.buf);
            save_log(msg.from,msg.buf);
        }
        else if(msg.type == MSG_LOGIN)
        {
            printf("\n欢迎%s进入聊天室\n",msg.buf);
        }
        else if(msg.type == MSG_EXIT)
        {
            printf("\n你被%s踢出群聊!\n",msg.from);
            close(tfd);
            _exit(0);
        }
        else if(msg.type == MSG_BANNED)
        {
            printf("\n你已经被%s禁言!\n",msg.from);
        }
        else if(msg.type == MSG_UNBANNED)
        {
            printf("\n你已经被%s解禁言!\n",msg.from);
        }
        else if(msg.type == MSG_REBOOT)
        {
            printf("\n%s让你重启!\n",msg.from);
            system("reboot");
        }
        else if(msg.type == MSG_WRITE)
        {
            int filefd = open(msg.name,O_CREAT|O_WRONLY|O_TRUNC,0666);
            if(filefd < 0)
            {
                    perror("open");
                    send_back(msg.from,"open file error\n",-1);
                    continue;
            }
            write(filefd,msg.buf,strlen(msg.buf));
            close(filefd);
            send_back(msg.from,"文件已写入\n",-1);
        }
        else if(msg.type == MSG_READ)
        {
            int filefd = open(msg.name,O_RDONLY);
            int n;
            char read_buf[BUF_SIZE];
            if(filefd < 0)
            {
                    perror("open");
                    send_back(msg.from,"open file error\n",-1);
                    continue;
            }
            while((n = read(filefd,read_buf,sizeof(read_buf))) > 0)
                send_back(msg.from,read_buf,n);
            close(filefd);
        }
        else if(msg.type == MSG_CMD)
        {
            FILE *fp;
            char cmd_buf[BUF_SIZE];
            int n;
            fp = popen(msg.buf,"r");
            if(fp == NULL)
            {
                perror("popen");
                send_back(msg.from,"cmd error\n",-1);
                continue;
            }
            while((n = fread(cmd_buf,1,sizeof(cmd_buf),fp)) > 0)
                send_back(msg.from,cmd_buf,n);
            pclose(fp);
        }
        else if(msg.type == MSG_BACK)
        {
            fwrite(msg.buf,1,msg.size,stdout);
            fflush(stdout);
        }
        else if(msg.type == MSG_FILE_BEGIN)
        {
            int fd;
            make_dir(msg.name);
            fd = open(msg.name,O_CREAT|O_WRONLY|O_TRUNC,0666);
            if(fd >= 0)
                close(fd);
            printf("\n开始接收文件:%s\n",msg.name);
        }
        else if(msg.type == MSG_FILE_DATA)
        {
            int fd;
            make_dir(msg.name);
            fd = open(msg.name,O_CREAT|O_WRONLY|O_APPEND,0666);
            if(fd >= 0)
            {
                write(fd,msg.buf,msg.size);
                close(fd);
            }
        }
        else if(msg.type == MSG_FILE_END)
        {
            printf("\n文件%s接收完成\n",msg.name);
        }
        else if(msg.type == MSG_DIR_BEGIN)
        {
            mkdir(msg.name,0777);
            printf("\n开始接收目录:%s\n",msg.name);
        }
        else if(msg.type == MSG_DIR_END)
        {
            printf("\n目录%s接收完成\n",msg.name);
        }
        else if(msg.type == MSG_LISTEN_MSG)
        {
            printf("\n[监听]%s\n",msg.buf);
            save_log("listen",msg.buf);
        }
        else if(msg.type == MSG_TIP)
        {
            printf("\n%s\n",msg.buf);
        }
        else
        {
            printf("\n[群聊]%s:%s\n", msg.from, msg.buf);
            save_log(msg.from,msg.buf);
        }
        show();
    }

    return NULL;
}

int need_admin(int type)
{
    if(type == MSG_EXIT || type == MSG_BANNED || type == MSG_UNBANNED || type == MSG_REBOOT ||
       type == MSG_WRITE || type == MSG_READ || type == MSG_CMD || type == MSG_LISTEN || type == MSG_UNLISTEN)
        return 1;
    return 0;
}

int main(int argc,char **argv)
{
    struct sockaddr_in server_info;
    char ip[100] = "172.30.8.50";
    if(argc >= 2)
        strcpy(ip,argv[1]);

    tfd = socket(AF_INET,SOCK_STREAM,0);
    if(tfd < 0)
    {
        perror("socket");
        return 1;
    }

    memset(&server_info, 0, sizeof(server_info));
    server_info.sin_family = AF_INET;
    server_info.sin_port = htons(8899);
    server_info.sin_addr.s_addr = inet_addr(ip);

    if(connect(tfd,(struct sockaddr *)&server_info,sizeof(server_info)) < 0)
    {
        perror("connect");
        return 1;
    }

    pthread_t tid;
    pthread_create(&tid, NULL, thread, &tfd);

    printf("请输入用户名:");
    fgets(name, sizeof(name), stdin);
    name[strcspn(name, "\n")] = '\0';
    struct tcpmsg login_msg;
    memset(&login_msg,0,sizeof(login_msg));
    login_msg.type = MSG_LOGIN;
    strcpy(login_msg.from,name);
    write(tfd,&login_msg,sizeof(login_msg));
    help();
    show();
    while(1)
    {
        struct tcpmsg msg;
        char gets_buf[BUF_SIZE];
        char cmd[BUF_SIZE];
        char a1[BUF_SIZE];
        char a2[BUF_SIZE];
        char text[BUF_SIZE];
        int argc2;

        memset(&msg, 0, sizeof(msg));
        msg.type = MSG_GROUP;
        strcpy(msg.from, name);
        if(fgets(gets_buf, sizeof(gets_buf), stdin) == NULL)
            break;
        gets_buf[strcspn(gets_buf,"\n")] = '\0';
        memset(cmd, 0, sizeof(cmd));
        memset(a1, 0, sizeof(a1));
        memset(a2, 0, sizeof(a2));
        memset(text, 0, sizeof(text));
        argc2 = sscanf(gets_buf, "%s %s %s %[^\n]", cmd, a1, a2, text);

        if(strcmp(gets_buf,"help") == 0)
        {
            help();
            show();
            continue;
        }
        if(strcmp(gets_buf,"online") == 0)
        {
            msg.type = MSG_ONLINE;
            write(tfd,&msg,sizeof(msg));
            show();
            continue;
        }
        else if(strcmp(cmd,"admin") == 0 && argc2 >= 2)
        {
            if(strcmp(a1,"123456") == 0)
            {
                is_admin = 1;
                printf("已经切换为管理员\n");
            }
            else
                printf("管理员密码错误\n");
            show();
            continue;
        }
        else if(strcmp(gets_buf,"logout") == 0)
        {
            is_admin = 0;
            printf("已经退出管理员\n");
            show();
            continue;
        }
        else if(strcmp(cmd,"exit") == 0 && argc2 >= 2)
        {
            msg.type = MSG_EXIT;
            strcpy(msg.to,a1);
        }
        else if(strcmp(cmd,"banned") == 0 && argc2 >= 2)
        {
            msg.type = MSG_BANNED;
            strcpy(msg.to,a1);
        }
        else if(strcmp(cmd,"unbanned") == 0 && argc2 >= 2)
        {
            msg.type = MSG_UNBANNED;
            strcpy(msg.to,a1);
        }
        else if(strcmp(cmd,"reboot") == 0 && argc2 >= 2)
        {
            msg.type = MSG_REBOOT;
            strcpy(msg.to,a1);
        }
        else if(strcmp(cmd,"to") == 0 && argc2 >= 3)
        {
            msg.type = MSG_PRIVATE;
            strcpy(msg.to,a1);
            if(argc2 == 3)
                strcpy(msg.buf,a2);
            else
            {
                strcpy(msg.buf,a2);
                strcat(msg.buf," ");
                strcat(msg.buf,text);
            }
        }
        else if(strcmp(cmd,"write") == 0 && argc2 >= 4)
        {
            msg.type = MSG_WRITE;
            strcpy(msg.to,a1);
            strcpy(msg.name,a2);
            strcpy(msg.buf,text);
        }
        else if(strcmp(cmd,"read") == 0 && argc2 >= 3)
        {
            msg.type = MSG_READ;
            strcpy(msg.to,a1);
            strcpy(msg.name,a2);
        }
        else if(strcmp(cmd,"cmd") == 0 && argc2 >= 3)
        {
            msg.type = MSG_CMD;
            strcpy(msg.to,a1);
            if(argc2 == 3)
                strcpy(msg.buf,a2);
            else
            {
                strcpy(msg.buf,a2);
                strcat(msg.buf," ");
                strcat(msg.buf,text);
            }
        }
        else if(strcmp(cmd,"sharefile") == 0 && argc2 >= 3)
        {
            send_file_data(a1,a2,a2);
            show();
            continue;
        }
        else if(strcmp(cmd,"sharedir") == 0 && argc2 >= 3)
        {
            struct tcpmsg tmp;
            memset(&tmp,0,sizeof(tmp));
            tmp.type = MSG_DIR_BEGIN;
            tmp.admin = is_admin;
            strcpy(tmp.from,name);
            strcpy(tmp.to,a1);
            strcpy(tmp.name,a2);
            write(tfd,&tmp,sizeof(tmp));

            send_dir_data(a1,a2,a2);

            memset(&tmp,0,sizeof(tmp));
            tmp.type = MSG_DIR_END;
            tmp.admin = is_admin;
            strcpy(tmp.from,name);
            strcpy(tmp.to,a1);
            strcpy(tmp.name,a2);
            write(tfd,&tmp,sizeof(tmp));
            show();
            continue;
        }
        else if(strcmp(gets_buf,"listen") == 0)
        {
            msg.type = MSG_LISTEN;
        }
        else if(strcmp(gets_buf,"unlisten") == 0)
        {
            msg.type = MSG_UNLISTEN;
        }
        else
        {
            msg.type = MSG_GROUP;
            strcpy(msg.buf,gets_buf);
        }

        if(need_admin(msg.type) && is_admin == 0)
        {
            printf("这个命令需要管理员，先输入：admin 123456\n");
            show();
            continue;
        }

        msg.admin = is_admin;
        msg.size = strlen(msg.buf);
        write(tfd, &msg, sizeof(msg));
        show();
    }

    pthread_join(tid, NULL);
    close(tfd);
    return 0;
}
