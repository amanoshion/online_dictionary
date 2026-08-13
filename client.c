#include <stdio.h>
#include <string.h>
#include <sqlite3.h>    // -lsqlite3
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define ERROR -1
#define OK 0
#define N 64
#define M 256

#define PORT 8888
#define IP_ADDRESS "192.168.1.100"

int interface = 1;
enum Type {
    Register,
    Login,
    Search,
    History,
    Error
};
typedef struct {
    enum Type type;
    char info[N];   // R/L/S/H/E
    char data[M];   // R/L/S/H/E
} MSG;
MSG msg;

// interface
void show_func1() {
    printf("1) register\n");
    printf("2) login\n");
    printf("3) quit\n");
}

void show_func2() {
    printf("1) search\n");
    printf("2) history\n");
    printf("3) quit\n");
}

// send msg struct
void send_func(enum Type type, char *str_info, char *str_data, int client_fd) {
    printf("start send\n");
	memset(&msg, 0, sizeof(msg));
	msg.type = type;
    if (str_info != NULL) {
        strcpy(msg.info, str_info);
    }
    if (str_data != NULL) {
        strcpy(msg.data, str_data);
    }
	send(client_fd, &msg, sizeof(msg), 0);
	return;
}
// recv msg struct
void recv_func(int clientfd) {
    printf("start recv\n");
    // handle recieve
    int ret_recv;
    if ((ret_recv = recv(clientfd, &msg, sizeof(msg), 0)) > 0) {
        switch(msg.type) {
            case Register:
                printf("%s\n", msg.info);
                if (strcmp(msg.info, "OK") == 0) {
                    printf("registe success\n");
                } 
                break;
            case Login:
                printf("%s\n", msg.info);
                if (strcmp(msg.info, "ALLOWED") == 0) {
                    interface = 2;
                }
                break;
            case Search:
                printf("%s\n", msg.data);
                break;
            case History:
                printf("%s\n", msg.data);
                break;
            case Error:
                printf("%s\n", msg.info);
                break;
        }
    } else if (ret_recv < 0) {
        perror("recv fail");
    }
}
// operation handler
void register_handler(int client_fd) {
    printf("start register\n");
    char name[N] = {0};
    char passwd[N] = {0};
    printf("input username: \n");
    scanf("%s", name);
    printf("input passwd: \n");
    scanf("%s", passwd);

    send_func(Register, name, passwd, client_fd);
    recv_func(client_fd);
}

void login_handler(int client_fd) {
    printf("start login\n");
    char name[N] = {0};
    char passwd[N] = {0};
    printf("input username: \n");
    scanf("%s", name);
    printf("input passwd: \n");
    scanf("%s", passwd);

    send_func(Login, name, passwd, client_fd);
    recv_func(client_fd);
}

void search_handler(int client_fd) {
    printf("start search\n");
    char word[N] = {0};
    printf("input word: \n");
    scanf("%s", word);

    send_func(Search, word, NULL, client_fd);
    recv_func(client_fd);
}

void history_handler(int client_fd) {  
    printf("start history\n"); 
    send_func(History, NULL, NULL, client_fd);
    recv_func(client_fd);
}

int main(int argc, const char *argv[]) {

    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientfd == -1) {
        perror("create socket fail");
        return ERROR;
    }
    struct sockaddr_in sockaddr;
    memset(&sockaddr, 0, sizeof(sockaddr));
    sockaddr.sin_family = AF_INET;
    sockaddr.sin_port = htons(PORT);
    sockaddr.sin_addr.s_addr = inet_addr(IP_ADDRESS);

    socklen_t socklen = sizeof(sockaddr);
    
    int command;
	
    int connect_ret = connect(clientfd, (struct sockaddr *)&sockaddr, socklen);
    if (connect_ret == -1) {
        perror("connect to server fail");
        return ERROR;
    }
    printf("connected\n");
    int status = 1;
    while(status) {
        // handle send
        if (interface == 1) {       // before login
            show_func1();
            scanf("%d", &command);
            switch(command) {
                case 1:     // register
                    register_handler(clientfd);
                    continue;
                case 2:     // login
                    login_handler(clientfd);
                    continue;
                case 3:     // quit
                    status = 0;
                    continue;
                default:
                    continue;
            }
        } else if (interface == 2) {    // after login 
            show_func2();
            scanf("%d", &command);
            switch(command) {
                case 1:     // search
                    search_handler(clientfd);
                    continue;
                case 2:     // history
                    history_handler(clientfd);
                    continue;
                case 3:     // quit
                    status = 0;
                    continue;
                default:
                    continue;
            }
        }
            
	}

    printf("quit\n");
    exit(EXIT_SUCCESS);
} 
