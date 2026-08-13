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
#include <signal.h>

#define DB_PATH "test.db"
#define DIC_PATH "./dict.txt"
#define ERROR -1
#define OK 0
#define N 64
#define M 256

#define PORT 8888
#define IP_ADDRESS "192.168.1.100"

#define USER_TABLE "user_table"
#define HISTORY_TABLE "history_table"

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
sqlite3 *ppdb;
char *errmsg;

// db
int ini_db() {
    printf("start ini db\n");
    char create_user_table[M] = {0};
    sprintf(create_user_table, "CREATE TABLE IF NOT EXISTS %s(name TEXT PRIMARY KEY, passwd TEXT);", USER_TABLE);

    char create_history_table[M] = {0};
    sprintf(create_history_table, "CREATE TABLE IF NOT EXISTS %s(name TEXT, date TEXT, word TEXT);", HISTORY_TABLE);
    int ret;
    ret = sqlite3_open(DB_PATH, &ppdb); 
    if (ret != SQLITE_OK) {
        printf("sqlite3 open fail : %s\n", sqlite3_errmsg(ppdb));
        return ERROR;
    }

    ret = sqlite3_exec(ppdb, create_user_table, NULL, NULL, &errmsg);
    if (ret != SQLITE_OK) {
        printf("sqlite3 exec create table1 fail : %s\n", sqlite3_errmsg(ppdb));
    }
    printf("table create\n");
    ret = sqlite3_exec(ppdb, create_history_table, NULL, NULL, &errmsg);
    if (ret != SQLITE_OK) {
        printf("sqlite3 exec create table2 fail : %s\n", sqlite3_errmsg(ppdb));
    }
    printf("table create\n");

    sqlite3_close(ppdb);
    return OK;
}

int operate_db(char *exec_string) {
    printf("start operate db\n");
    int ret;
    ret = sqlite3_open(DB_PATH, &ppdb); 
    if (ret != SQLITE_OK) {
        printf("sqlite3 open fail : %s\n", sqlite3_errmsg(ppdb));
        return ERROR;
    }

    ret = sqlite3_exec(ppdb, exec_string, NULL, NULL, &errmsg);
    if (ret != SQLITE_OK) {
        printf("sqlite3 exec fail : %s\n", sqlite3_errmsg(ppdb));
        sqlite3_close(ppdb);
        return ERROR;
    }
    sqlite3_close(ppdb);
    return OK;
}

// send msg struct
void send_func(enum Type type, char *str_info, char *str_data, int client_fd) {
    printf("start send a msg\n");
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

// operation handlers
int search_handler(char *str_info, int client_fd) {
    printf("start search\n");
    FILE *fd = fopen(DIC_PATH, "r"); 
    int found = 0;
    char line[M] = {0};
    char word[N] = {0};
    strncpy(word, str_info, strlen(str_info));
    while(!found) {
        char *ret_fgets = fgets(line, M, fd);
        if (ret_fgets == NULL) {
            send_func(Error, "error happen while search or word not exist", NULL, client_fd);
            return ERROR;
        }
        int word_len = strcspn(line, " ");
        if (strncmp(line, word, strlen(word)) == 0 && word_len == strlen(word)) {
            found = 1;
        }
    }
    send_func(Search, NULL, line, client_fd);
    return OK;
}

int history_handler(char *user_name, int client_fd) {
    printf("start history\n");
	char select_history[M] = {0};
	sprintf(select_history, "SELECT * FROM %s WHERE name = \"%s\"", HISTORY_TABLE, user_name);
    char result_history[M] = {0};
    
    int ret = sqlite3_open(DB_PATH, &ppdb); 
    if (ret != SQLITE_OK) {
        printf("sqlite3 open fail : %s\n", sqlite3_errmsg(ppdb));
        return ERROR;
    }

    char **presult;
    int nrow;
    int ncolumn;
    sqlite3_get_table(ppdb, select_history, &presult, &nrow, &ncolumn, &errmsg);

    for(int i = 0; i < nrow*ncolumn; i++) {
        strcat(result_history, presult[i]);
        if (((i + 1) % ncolumn ) == 0) {
            strcat(result_history, "\n\0");
        }
    }
    send_func(History, NULL, result_history, client_fd);
    sqlite3_free_table(presult);

    sqlite3_close(ppdb);
    
	return OK;
}

int login_handler(char *name, char *passwd, int client_fd, int *status, char *current_user) {
    printf("start login\n");
    if (strlen(name) > 80 || strlen(passwd) > 80) {
        send_func(Error, "name or password too long", NULL, client_fd);
        return ERROR;
    }
    char login_check[M] = {0};
    sprintf(login_check, "SELECT * from %s WHERE name = \"%s\"", USER_TABLE, msg.info);

    int ret = sqlite3_open(DB_PATH, &ppdb); 
    if (ret != SQLITE_OK) {
        printf("sqlite3 open fail : %s\n", sqlite3_errmsg(ppdb));
        return ERROR;
    }
    char **presult;
    int nrow;
    int ncolumn;
    sqlite3_get_table(ppdb, login_check, &presult, &nrow, &ncolumn, &errmsg);

    if (strncmp(presult[3], msg.data, strlen(msg.data)) == 0 && nrow == 1) {
        *status = 2;    // 2 : already login in
        strncpy(current_user, name, strlen(name));
        send_func(Login, "ALLOWED", NULL, client_fd);
    } else {
        send_func(Error, "name or passwd incorrect", NULL, client_fd);
    }
    sqlite3_free_table(presult);

    sqlite3_close(ppdb);
    return OK;
}

int register_handler(char *info, char *passwd, int client_fd) {
    printf("start register\n");
    if (strlen(info) > N || strlen(passwd) > N) {
        send_func(Error, "name or password too long", NULL, client_fd);
        return ERROR;
    }

    char insert_into_user_table[M] = {0};

    sprintf(insert_into_user_table, "INSERT INTO %s VALUES( \"%s\", \"%s\");", USER_TABLE, info, passwd);

    int ret = operate_db(insert_into_user_table);
    if (ret == ERROR) {
        send_func(Error, "user name exist", NULL, client_fd);
    } else {
        send_func(Register, "OK", NULL, client_fd);
    }
    return OK;
}
// signal

void signal_func(int sig) {
    if (sig == SIGINT) {
        for (int i = 0; i < 9999; i++) {
            waitpid(0, NULL, WNOHANG);
        }
        exit(EXIT_SUCCESS); 
    }
}
int main(int argc, const char *argv[]) {

    signal(SIGINT, signal_func);
    ini_db();

    int listenfd;
    listenfd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenfd < 0) {
        perror("listen fail");
    }
    struct sockaddr_in sockaddr = {0};
    //memset(&sockaddr, 0, sizeof(sockaddr));
    sockaddr.sin_family = AF_INET;
    sockaddr.sin_port = htons(PORT);
    sockaddr.sin_addr.s_addr = inet_addr(IP_ADDRESS);

    socklen_t socklen = sizeof(sockaddr);
    int bind_ret = bind(listenfd, (struct sockaddr *)&sockaddr, socklen);
    if (bind_ret < 0) {
        perror("bind fail");
    }
    int listen_ret = listen(listenfd, 5);
    if (listen_ret < 0) {
        perror("listen fail");
    }

    while(1) {
        int client_fd = accept(listenfd, (struct sockaddr *)&sockaddr, &socklen);
        if (client_fd == -1) {
            printf("accept fail\n");
            return ERROR;
        }
        // create child fork
        pid_t pid = fork();
        if (pid < 0) {     
            printf("create son process fail\n");
            return ERROR;
        } else if (pid > 0){   // dad
            continue;
        } else if (pid == 0) {   // son
            printf("son process created\n");
            int status = 1; // 1 : not login 2 : already login in
            char current_user[N] = {0};
            while(status) {
                int ret_recv = recv(client_fd, &msg, sizeof(msg), 0);
                if (ret_recv == -1) {
                    printf("recv fail\n");
                    return ERROR;
                }

                switch(msg.type) {
                    case Register:
                        register_handler(msg.info, msg.data, client_fd);
                        continue;
                    case Login:
                        login_handler(msg.info, msg.data, client_fd, &status, current_user);
                        continue;
                    case Search:
                        if (status == 1) {
                            send_func(Error, "not login in yet", NULL, client_fd);
                        } else {
                            search_handler(msg.info, client_fd);
                            char insert_history[M] = {0};
                            time_t now = time(NULL);
                            struct tm *t = localtime(&now);
                            char time_buf[64];
                            strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", t);

                            sprintf(insert_history, "INSERT INTO %s VALUES( \"%s\", \"%s\", \"%s\")", HISTORY_TABLE, current_user, time_buf, msg.info);
                            operate_db(insert_history);
                        }
                        continue;
                    case History:
                        history_handler(current_user, client_fd);
                        continue;
                    default:
                        continue;
                }
                memset(&msg, 0, sizeof(msg));
            }
        }

    }

    for (int i = 0; i < 9999; i++) {
        waitpid(0, NULL, WNOHANG);
    }
    close(listenfd);
    printf("quit");
    exit(EXIT_SUCCESS);
}
