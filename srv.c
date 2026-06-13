///////////////////////////////////////////////////////////////////////
// File Name : srv.c                                                 //
// Date : 2026/06/13                                               //
// OS : Ubuntu 20.04.6 LTS 64bits                                    //
//                                                                   //
// Author : Shim su jeong                                            //
// Student ID : 2044040241                                           //
// ----------------------------------------------------------------- //
// Title : System Programming Assignment #3-3 ( ftp server )         //
// Description : ...                                                 //
///////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <time.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/stat.h>
#include <dirent.h>
#include <pwd.h>
#include <grp.h>

#include <fcntl.h>

#define BUF_SIZE 50
#define RES_SIZE 10001

#define FLAGS (O_RDWR | O_CREAT | O_APPEND)
#define MODE (S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH)

char buff[BUF_SIZE];
char res_buff[RES_SIZE];
char log_buff[10500];

char rnfr[BUF_SIZE];
char clidir[BUF_SIZE];
char srvdir[BUF_SIZE];
int err = 0;
int att = 1;
int type = 0;
int logfp;
int res = 0;

struct passwd *pw; 
struct sockaddr_in server_addr, client_addr;
int server_fd, client_fd;

struct passwd *userpw;
char mtime[100];
struct tm * ti;

time_t t, log_in_t;

char* convert_str_to_addr(char *str, unsigned int *port);
void sh_int(int signum);
void NLST();
void LIST();
void PWD();
void CWD();
void CDUP();
void MKD();
void DELE();
void RMD();
void RNFR();
void RNTO();
void ERROR();
void PORT();
void RETR();
void STOR();
void TYPE();
void USER();
void PASS();
int compare(const void *a, const void *b);
int address_match(char* add1, char* add2);

///////////////////////////////////////////////////////////////////////
// main                                                              //
// ================================================================= //
// Input:                                                            //
//        int argc -> the count of command-line                      //
//        arguments the program was invoked with                     //
//        char** argv -> an array of pointers to                     //
//        the strings which are those arguments                      //
//                                                                   //
// Output:                                                           //
//        0 -> Exit Program Successfully                             //
//                                                                   //
// Purpose:                                                          //
//        authenticates users based on IP addresses,                 //
//        logging each interaction and handling signals gracefully.  //
//                                                                   //
///////////////////////////////////////////////////////////////////////

int main(int argc, char **argv) {
    uid_t uid = getuid();
    userpw = getpwuid(uid);            
    int n;
    int len;
    int port;
    signal(SIGINT, sh_int);                         //signal handler setting
    setenv("TZ", "KST-9", 1);                       //time set KST
    tzset();

    server_fd = socket(PF_INET, SOCK_STREAM, 0);

    memset(&server_addr, 0, sizeof(server_addr));   //server address setting
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(atoi(argv[1]));

    bind(server_fd, (struct sockaddr*) &server_addr, sizeof(server_addr));
    listen(server_fd, 5);
    logfp = open("logfile", FLAGS, MODE);

    time(&t);                                       //time
    
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);       

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s Server is started\n", mtime);     //logging
    write(logfp, log_buff, strlen(log_buff));

    while (1) {
        pid_t pid;
        len = sizeof(client_addr);
        client_fd = accept(server_fd, (struct sockaddr*) &client_addr, &len);   //client connect

        int check = 0;
        FILE *fp_checkIP; // FILE stream to check client’s IP
        char IP[20];
        fp_checkIP = fopen("access.txt", "r");              //file open

        while (fgets(IP, 20, fp_checkIP) != NULL) {
            if (address_match(inet_ntoa(client_addr.sin_addr), IP)) {
                check++;
                break;
            }
            else continue;
        }
        fclose(fp_checkIP);

        if (!check) {                                       //if not connect
            sprintf(res_buff, "550 Connected Error\n");
            write(client_fd, res_buff, RES_SIZE);
            write(1, res_buff, RES_SIZE);
            close(client_fd);
            continue;
        }

        if ((pid = fork()) < 0) {   //if fork error
            write(2, "Fork Error\n", strlen("Fork Error\n"));
        }
        else if (pid == 0) {        //if child process
            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%a %b %d %H:%M:%S %Z %Y", ti);     //current time
            char temp[250], motd[100];
            FILE *motd_file = fopen("motd", "r");
            fgets(motd, sizeof(motd), motd_file);
            fclose(motd_file);
            sprintf(temp, motd, mtime);

            sprintf(res_buff, "220 %s ready.\n", temp);
            write(client_fd, res_buff, RES_SIZE);                               //server connected
            write(1, res_buff, RES_SIZE);
            read(client_fd, clidir, BUF_SIZE);

            getcwd(srvdir, BUF_SIZE);
            while (1) {
                bzero(buff, BUF_SIZE);      //buffer reset
                bzero(res_buff, RES_SIZE);
                read(client_fd, buff, BUF_SIZE);

                if (strncmp(buff, "USER", 4) && strncmp(buff, "PASS", 4) && strncmp(buff, "PORT", 4)) {
                    time(&t);
                    bzero(mtime, 100);
                    ti = localtime(&t);
                    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

                    bzero(log_buff, 10500);
                    sprintf(log_buff, "%s [%s:%d] %s %s\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, buff);
                    write(logfp, log_buff, strlen(log_buff));
                }
                else if (strncmp(buff, "PORT", 4) == 0) {
                    time(&t);
                    bzero(mtime, 100);
                    ti = localtime(&t);
                    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

                    bzero(log_buff, 10500);
                    sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, buff);
                    write(logfp, log_buff, strlen(log_buff));       //logging
                }
                
                if (strstr(buff, "PWD") != NULL)          PWD();    //parsing
                else if (strstr(buff, "CWD") != NULL)     CWD();
                else if (strstr(buff, "CDUP") != NULL)    CDUP();
                else if (strstr(buff, "MKD") != NULL)     MKD();
                else if (strstr(buff, "DELE") != NULL)    DELE();
                else if (strstr(buff, "RMD") != NULL)     RMD();
                else if (strstr(buff, "RNFR") != NULL)    RNFR();
                else if (strstr(buff, "RNTO") != NULL)    RNTO();
                else if (strstr(buff, "USER") != NULL)    USER();
                else if (strstr(buff, "PASS") != NULL)    PASS();
                else if (strstr(buff, "TYPE") != NULL)    TYPE();
                else if (strstr(buff, "PORT") != NULL) {
                    PORT();
                    continue;
                }
                else if (strstr(buff, "QUIT") != NULL) {          //QUIT message send and break
                    strcpy(res_buff, "221 Goodbye.\n");
                    write(client_fd, res_buff, RES_SIZE);   
                    write(1, res_buff, RES_SIZE);
                    time(&t);
                    bzero(mtime, 100);
                    ti = localtime(&t);
                    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

                    bzero(log_buff, 10500);
                    sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
                    write(logfp, log_buff, strlen(log_buff));       //logging
                    break;
                }
                else                                      ERROR();

                write(client_fd, res_buff, RES_SIZE);
                write(1, res_buff, RES_SIZE);

                if (strncmp(buff, "USER", 4) && strncmp(buff, "PASS", 4) && strncmp(buff, "PORT", 4)) {
                    time(&t);
                    bzero(mtime, 100);
                    ti = localtime(&t);
                    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

                    bzero(log_buff, 10500);
                    sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
                    write(logfp, log_buff, strlen(log_buff));       //logging
                }
            }
            
            close(server_fd);
            close(client_fd);

            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%c", ti);     //current time

            bzero(log_buff, 10500);
            sprintf(log_buff, "%s [%s:%d] %s LOG_OUT\n[total service time : %ldsec]\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, t-log_in_t);
            write(logfp, log_buff, strlen(log_buff));       //logging
            exit(0);
        }
        else {                      //if parent process
            close(client_fd);
        }
    }
    close(logfp);
    close(server_fd);

    return 0;
}

///////////////////////////////////////////////////////////////////////
// sh_int                                                            //
// ================================================================= //
// Input:                                                            //
//         int signum -> signal num                                  //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//        If INT Signal occur                                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void sh_int(int signum) {
    time(&t);
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s Server is terminated\n", mtime);
    write(logfp, log_buff, strlen(log_buff));

    close(logfp);
    close(server_fd);
    exit(0);
}

///////////////////////////////////////////////////////////////////////
// address_match                                                     //
// ================================================================= //
// Input:                                                            //
//        char* add1 -> client address                               //
//        char* add2 -> whitelist address                            //
//                                                                   //
// Output:                                                           //
//        0 -> Fail                                                  //
//        1 -> Success                                               //
//                                                                   //
// Purpose:                                                          //
//        Compares two IP addresses                                  //
//        to verify client access permissions.                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

int address_match(char* add1, char* add2) {
    char *tok1[4], *tok2[4];
    tok1[0] = strtok(add1, ".");        // address 1 tokenization
    tok1[1] = strtok(NULL, ".");
    tok1[2] = strtok(NULL, ".");
    tok1[3] = strtok(NULL, ".");

    tok2[0] = strtok(add2, ".");        // address 2 tokenization
    tok2[1] = strtok(NULL, ".");
    tok2[2] = strtok(NULL, ".");
    tok2[3] = strtok(NULL, ".");

    for (int i = 0; i < 4; i++) {       // compare
        if (tok2[i][0] == '*' || !strcmp(tok1[i], tok2[i])) continue;
        else return 0;
    }
    return 1;
}

///////////////////////////////////////////////////////////////////////
// convert_str_to_addr                                               //
// ================================================================= //
// Input:                                                            //
//        char* str -> String to convert                             //
//        unsigned int * port -> converted port number               //
//                                                                   //
// Output:                                                           //
//        char* -> Converted IP Address                              //
// Purpose:                                                          //
//        Functions that receive strings and convert them            //
//        to IP address and port number                              //
//                                                                   //
///////////////////////////////////////////////////////////////////////

char* convert_str_to_addr(char *str, unsigned int *port) {
    char *addr = (char *)malloc(16);
    int ip_parts[4];
    int p1, p2;

    sscanf(str, "PORT %d,%d,%d,%d,%d,%d\n", &ip_parts[0], &ip_parts[1], &ip_parts[2], &ip_parts[3], &p1, &p2);  //parsing

    sprintf(addr, "%d.%d.%d.%d", ip_parts[0], ip_parts[1], ip_parts[2], ip_parts[3]);                           //make IP address

    *port = p1 * 256 + p2;                                                                                      //make Port number

    return addr;
}

///////////////////////////////////////////////////////////////////////
// compare                                                           //
// ================================================================= //
// Input:                                                            //
//         const void* -> first parameter                            //
//         const void* -> second parameter                           //
// Output:                                                           //
//         int -> Results using the strcmp function                  //
//                                                                   //
// Purpose:                                                          //
//         Use the strcmp function after type conversion             //
//                                                                   //
///////////////////////////////////////////////////////////////////////

int compare(const void *a, const void *b) {
    const char *str1 = *(const char **)a;       // Type conversion
    const char *str2 = *(const char **)b;
    return strcmp(str1, str2);
}

///////////////////////////////////////////////////////////////////////
// NLST                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle NLST commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void NLST() {
    DIR *dp = NULL;
    struct dirent *dirp = NULL;
    struct stat st;
    struct passwd *pw;
    struct group *grp;
    struct tm *time;
    
    char* filename[1000];
    char *buf[3];
    int i = 0, cnt = 0;

    buf[0] = strtok(buff, " ");   //Parsing
    buf[1] = strtok(NULL, " ");
    buf[2] = strtok(NULL, " ");

    if (buf[1] == NULL) {
        dp = opendir(".");          //current directory
        dirp = readdir(dp);
        
        while (dirp != NULL) {      //read file
            if (dirp->d_name[0] != '.') filename[i++] = dirp->d_name;
            dirp = readdir(dp);
        }
        
        qsort(filename, i, sizeof(char*), compare); //sorting

        for (int j = 0; j < i; j++) {       //print filename
            strcat(res_buff, filename[j]);
            lstat(filename[j], &st);
            if (S_ISDIR(st.st_mode)) {      //if it is directory, print '/'
                strcat(res_buff, "/");
            }
            strcat(res_buff, "\n");
        }
    }
    else if (strstr(buf[1], "-al")) {
        if (buf[2] == NULL) {
            dp = opendir(".");      //current directory
            dirp = readdir(dp);
            
            while (dirp != NULL) {  //read file
                filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {
                lstat(filename[j], &st);
                
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
                else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
                else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
                else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
                else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
                else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
                else strcat(res_buff, "-");

                strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
                strcat(res_buff, "\t");
                
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

                if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
                }
                else strcat(res_buff, pw->pw_name);
                strcat(res_buff, "\t");

                if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
                }
                else strcat(res_buff, grp->gr_name);
                strcat(res_buff, "\t");

                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size
                
                char mtime[100];
                time = localtime(&st.st_mtime);
                strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);     //modified time
                strcat(res_buff, mtime);
                strcat(res_buff, "\t");

                strcat(res_buff, filename[j]);   //file name
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
                strcat(res_buff, "\n");
            }
        }
        else {
            lstat(buf[2], &st);
            dp = opendir(buf[2]);
            if (dp != NULL) dirp = readdir(dp);
            else {
                if (access(buf[2], F_OK) == 0) {
                    stat(buf[2], &st);
                    if (S_ISDIR(st.st_mode)) {
                        strcpy(res_buff, "Error : cannot access");             //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                    else {
                        strcpy(res_buff, "Error : No such file or directory"); //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                }
                else {
                    strcpy(res_buff, "Error : No such file or directory");     //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
            }
            
            while (dirp != NULL) {  //read file
                filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {
                char temp[100];
                
                strcpy(temp, buf[2]);
                strcat(temp, "/");
                strcat(temp, filename[j]);
                lstat(temp, &st);
                
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
                else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
                else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
                else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
                else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
                else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
                else strcat(res_buff, "-");
                
                strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
                strcat(res_buff, "\t");
                
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

                if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
                }
                else strcat(res_buff, pw->pw_name);
                strcat(res_buff, "\t");

                if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
                }
                else strcat(res_buff, grp->gr_name);
                strcat(res_buff, "\t");
                
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size

                char mtime[100];
                time = localtime(&st.st_mtime);
                strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);        //modified time
                strcat(res_buff, mtime);
                strcat(res_buff, "\t");

                strcat(res_buff, filename[j]);       //file name
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
                strcat(res_buff, "\n");
            }
        }
    }
    else if (strstr(buf[1], "-a")) {
        if (buf[2] == NULL) {
            dp = opendir(".");
            dirp = readdir(dp);
            
            while (dirp != NULL) {      //read file
                filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {       //print file name
                strcat(res_buff, filename[j]);
                lstat(filename[j], &st);
                if (S_ISDIR(st.st_mode)) {
                    strcat(res_buff, "/");           //if it is directory print '/'
                }
                strcat(res_buff, "\n");
            }
        }
        else {
            lstat(buf[2], &st);

            dp = opendir(buf[2]);
            if (dp != NULL) dirp = readdir(dp);
            else {
                if (access(buf[2], F_OK) == 0) {
                    stat(buf[2], &st);
                    if (S_ISDIR(st.st_mode)) {
                        strcpy(res_buff, "Error : cannot access");             //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                    else {
                        strcpy(res_buff, "Error : No such file or directory"); //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                }
                else {
                    strcpy(res_buff, "Error : No such file or directory");     //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
            }
            
            while (dirp != NULL) {  //read file
                filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {
                char temp[100];
                strcpy(temp, buf[2]);
                strcat(temp, "/");
                strcat(temp, filename[j]);
                lstat(temp, &st); 
                strcat(res_buff, filename[j]);
                if (S_ISDIR(st.st_mode)) {
                    strcat(res_buff, "/");           //if it is directory print '/'
                }
                strcat(res_buff, "\n");
            }
        }
    }
    else if (strstr(buf[1], "-l")) {
        if (buf[2] == NULL) {
            dp = opendir(".");      //current directory
            dirp = readdir(dp);
            
            while (dirp != NULL) {  //read file
                if (dirp->d_name[0] != '.') filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {
                lstat(filename[j], &st);
                
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
                else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
                else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
                else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
                else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
                else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
                else strcat(res_buff, "-");

                strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
                strcat(res_buff, "\t");
                
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

                if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
                }
                else strcat(res_buff, pw->pw_name);
                strcat(res_buff, "\t");

                if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
                }
                else strcat(res_buff, grp->gr_name);
                strcat(res_buff, "\t");

                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size
                
                char mtime[100];
                time = localtime(&st.st_mtime);
                strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);        //modified time
                strcat(res_buff, mtime);
                strcat(res_buff, "\t");

                strcat(res_buff, filename[j]);       //file name
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
                strcat(res_buff, "\n");
            }
        }
        else {
            lstat(buf[2], &st);

            dp = opendir(buf[2]);
            if (dp != NULL) dirp = readdir(dp);
            else {
                if (access(buf[2], F_OK) == 0) {
                    stat(buf[2], &st);
                    if (S_ISDIR(st.st_mode)) {
                        strcpy(res_buff, "Error : cannot access");             //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                    else {
                        strcpy(res_buff, "Error : No such file or directory"); //Print error message
                        strcpy(buff, res_buff);
                        err = 1;
                        return;
                    }
                }
                else {
                    strcpy(res_buff, "Error : No such file or directory");     //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
            }
            
            while (dirp != NULL) {  //read file
                if (dirp->d_name[0] != '.') filename[i++] = dirp->d_name;
                dirp = readdir(dp);
            }
            
            qsort(filename, i, sizeof(char*), compare); //sorting

            for (int j = 0; j < i; j++) {
                char temp[100];
                strcpy(temp, buf[2]);
                strcat(temp, "/");
                strcat(temp, filename[j]);
                lstat(temp, &st);
                
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
                else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
                else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
                else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
                else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
                else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
                else strcat(res_buff, "-");

                strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
                strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
                strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
                strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
                strcat(res_buff, "\t");
                
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

                if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
                }
                else strcat(res_buff, pw->pw_name);
                strcat(res_buff, "\t");

                if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                    snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
                }
                else strcat(res_buff, grp->gr_name);
                strcat(res_buff, "\t");

                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size
                
                char mtime[100];
                time = localtime(&st.st_mtime);
                strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);    //modified time
                strcat(res_buff, mtime);
                strcat(res_buff, "\t");

                strcat(res_buff, filename[j]);       //file name
                if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
                strcat(res_buff, "\n");
            }
        }
    }
    else {
        lstat(buf[1], &st);

        dp = opendir(buf[1]);
        if (dp != NULL) dirp = readdir(dp);
        else {
            if (access(buf[1], F_OK) == 0) {
                stat(buf[1], &st);
                if (S_ISDIR(st.st_mode)) {
                    strcpy(res_buff, "Error : cannot access");             //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
                else {
                    strcpy(res_buff, "Error : No such file or directory"); //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
            }
            else {
                strcpy(res_buff, "Error : No such file or directory");     //Print error message
                strcpy(buff, res_buff);
                err = 1;
                return;
            }
        }
        while (dirp != NULL) {  //read file
            if (dirp->d_name[0] != '.') filename[i++] = dirp->d_name;
            dirp = readdir(dp);
        }
        
        qsort(filename, i, sizeof(char*), compare); //sorting
        for (int j = 0; j < i; j++) {       //print file name
            char temp[100];
            strcpy(temp, buf[1]);
            strcat(temp, "/");
            strcat(temp, filename[j]);
            lstat(temp, &st);
            strcat(res_buff, filename[j]);
            if (S_ISDIR(st.st_mode)) {
                strcat(res_buff, "/");           //if it is directory print '/'
            }
            strcat(res_buff, "\n");
        }
    }
}

///////////////////////////////////////////////////////////////////////
// LIST                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle LIST commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void LIST() {
    DIR *dp = NULL;
    struct dirent *dirp = NULL;
    struct stat st;
    struct passwd *pw;
    struct group *grp;
    struct tm *time;
    
    char* filename[100];
    char *buf[3];
    int i = 0, cnt = 0;

    buf[0] = strtok(buff, " ");
    buf[1] = strtok(NULL, " ");
    if (buf[1] == NULL) {
        dp = opendir(".");      //current directory
        dirp = readdir(dp);
                
        while (dirp != NULL) {  //read file
            filename[i++] = dirp->d_name;
            dirp = readdir(dp);
        }
                
        qsort(filename, i, sizeof(char*), compare); //sorting

        for (int j = 0; j < i; j++) {
            lstat(filename[j], &st);
                    
            if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
            else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
            else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
            else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
            else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
            else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
            else strcat(res_buff, "-");

            strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
            strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
            strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
            strcat(res_buff, "\t");
                    
            snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

            if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
            }
            else strcat(res_buff, pw->pw_name);
            strcat(res_buff, "\t");

            if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
            }
            else strcat(res_buff, grp->gr_name);
            strcat(res_buff, "\t");

            snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size
            
            char mtime[100];
            time = localtime(&st.st_mtime);
            strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);     //modified time
            strcat(res_buff, mtime);
            strcat(res_buff, "\t");

            strcat(res_buff, filename[j]);   //file name
            if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
            strcat(res_buff, "\n");
        }
    }
    else {
        lstat(buf[1], &st);

        dp = opendir(buf[1]);
        if (dp != NULL) dirp = readdir(dp);
        else {
            if (access(buf[1], F_OK) == 0) {
                stat(buf[1], &st);
                if (S_ISDIR(st.st_mode)) {
                    strcpy(res_buff, "Error : cannot access");             //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
                else {
                    strcpy(res_buff, "Error : No such file or directory"); //Print error message
                    strcpy(buff, res_buff);
                    err = 1;
                    return;
                }
            }
            else {
                strcpy(res_buff, "Error : No such file or directory");     //Print error message
                strcpy(buff, res_buff);
                err = 1;
                return;
            }
        }
        
        while (dirp != NULL) {  //read file
            filename[i++] = dirp->d_name;
            dirp = readdir(dp);
        }
        
        qsort(filename, i, sizeof(char*), compare); //sorting

        for (int j = 0; j < i; j++) {
            char temp[100];
            
            strcpy(temp, buf[1]);
            strcat(temp, "/");
            strcat(temp, filename[j]);
            lstat(temp, &st);
            
            if (S_ISDIR(st.st_mode)) strcat(res_buff, "d");          //mode
            else if (S_ISLNK(st.st_mode)) strcat(res_buff, "l");
            else if (S_ISCHR(st.st_mode)) strcat(res_buff, "c");
            else if (S_ISBLK(st.st_mode)) strcat(res_buff, "b");
            else if (S_ISFIFO(st.st_mode)) strcat(res_buff, "p");
            else if (S_ISSOCK(st.st_mode)) strcat(res_buff, "s");
            else strcat(res_buff, "-");
            
            strcat(res_buff, (st.st_mode & S_IRUSR) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWUSR) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXUSR) ? "x" : "-");
            strcat(res_buff, (st.st_mode & S_IRGRP) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWGRP) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXGRP) ? "x" : "-");
            strcat(res_buff, (st.st_mode & S_IROTH) ? "r" : "-");
            strcat(res_buff, (st.st_mode & S_IWOTH) ? "w" : "-");
            strcat(res_buff, (st.st_mode & S_IXOTH) ? "x" : "-");
            strcat(res_buff, "\t");
            
            snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_nlink);    //number of link

            if ((pw = getpwuid(st.st_uid)) == NULL) {   //user id
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_uid);
            }
            else strcat(res_buff, pw->pw_name);
            strcat(res_buff, "\t");

            if ((grp = getgrgid(st.st_gid)) == NULL) {   //group id
                snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d", st.st_gid);
            }
            else strcat(res_buff, grp->gr_name);
            strcat(res_buff, "\t");
            
            snprintf(res_buff + strlen(res_buff), BUF_SIZE, "%d\t", (int)st.st_size); //file size

            char mtime[100];
            time = localtime(&st.st_mtime);
            strftime(mtime, sizeof(mtime), "%b %d %H:%M", time);        //modified time
            strcat(res_buff, mtime);
            strcat(res_buff, "\t");

            strcat(res_buff, filename[j]);       //file name
            if (S_ISDIR(st.st_mode)) strcat(res_buff, "/");
            strcat(res_buff, "\n");
        }
    }
}

///////////////////////////////////////////////////////////////////////
// PWD                                                               //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle PWD commands                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void PWD() {
    char str[101];
    getcwd(str, 101);
    strcat(res_buff, "257 \"");
    strcat(res_buff, str);
    strcat(res_buff, "\" is current directory\n");   //Print success message
}

///////////////////////////////////////////////////////////////////////
// CWD                                                               //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle CWD commands                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void CWD() {
    char* buf;
    buf = strchr(buff, ' ');
    buf++;

    if (chdir(buf) == 0) {
        char str[101];
        getcwd(str, 101);
        strcpy(res_buff, "250 CWD command performed successfully.\n");              //Print success message
    }
    else {
        sprintf(res_buff, "550 %s: Can't find such file or directory.\n", buf);   //Print error message
        err = 1;
    }
    
    
}

///////////////////////////////////////////////////////////////////////
// CDUP                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle CDUP commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void CDUP() {
    if (chdir("..")== 0) {
        char str[101];
        getcwd(str, 101);
        strcat(res_buff, "250 CWD command performed successfully.\n");           //Print success message
    }
}

///////////////////////////////////////////////////////////////////////
// MKD                                                               //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle MKD commands                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void MKD() {
    char* buf;

    buf = strtok(buff, " ");
    buf = strtok(NULL, " ");
    while (buf != NULL) {
        if (mkdir(buf, 0666) != 0) {
            sprintf(res_buff, "550 %s: Can't find such file or directory.\n", buf);
        }
        else {
            strcat(res_buff, "250 MKD command performed successfully.\n");                       //Print Success message
        }

        buf = strtok(NULL, " ");
    }
}

///////////////////////////////////////////////////////////////////////
// DELE                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle DELE commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void DELE() {
    char* buf;

    buf = strtok(buff, " ");
    buf = strtok(NULL, " ");
    while (buf != NULL) {
        if (unlink(buf) != 0) {
            sprintf(res_buff, "550 %s: Can't find such file or directory.\n", buf);   //Print Error message
        }
        else {
            strcat(res_buff, "250 DELE command performed successfully.\n");                       //Print Success message
        }

        buf = strtok(NULL, " ");
    }
}

///////////////////////////////////////////////////////////////////////
// RMD                                                               //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle RMD commands                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void RMD() {
    char* buf;
    buf = strtok(buff, " ");
    buf = strtok(NULL, " ");
    while (buf != NULL) {
        if (rmdir(buf) != 0) {
            sprintf(res_buff, "550 %s: Can't find such file or directory.\n", buf);
        }
        else {
            strcat(res_buff, "250 RMD command performed successfully.\n");                       //Print Success message
        }
        buf = strtok(NULL, " ");
    }
}

///////////////////////////////////////////////////////////////////////
// RNFR                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle RNFR commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void RNFR() {
    char* buf1;

    buf1 = strtok(buff, " ");     //parsing
    buf1 = strtok(NULL, " ");

    if (access(buf1, F_OK) < 0) {
        sprintf(res_buff, "550 %s: Can't find such file or directory.\n", buf1);  //Print error message
    }
    else {
        strcpy(res_buff, "350 File exists, ready to rename.\n");       //Print success message
        strcpy(rnfr, buf1);
    }
}

///////////////////////////////////////////////////////////////////////
// RNTO                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle RNTO commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void RNTO() {
    char* buf1;

    buf1 = strtok(buff, " ");     //parsing
    buf1 = strtok(NULL, " ");
    
    if (rename(rnfr, buf1) != 0) {
        sprintf(res_buff, "550 %s: can't be renamed.\n", rnfr);  //Print error message
    }
    else {
        strcpy(res_buff, "250 RNTO command performed successfully.\n");
    }
}
///////////////////////////////////////////////////////////////////////
// ERROR                                                             //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle ERROR                               //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void ERROR() {
    err = 1;
    if (buff[0] == '0') strcpy(res_buff, "Error: Invalid option\n");                   //Print Error message
    else if (buff[0] == '1') strcpy(res_buff, "Error: argument is not required\n");
    else if (buff[0] == '2') strcpy(res_buff, "Error: argument is required\n");
    else if (buff[0] == '3') strcpy(res_buff, "Error: two argument is required\n");
    else if (buff[0] == '4') {
        char* buf = strtok(buff, " \n");
        buf = strtok(NULL, " \n");
        strcpy(res_buff, buf);
        strcat(res_buff, ": command not found\n");
    }

    strcpy(buff, res_buff);
}

///////////////////////////////////////////////////////////////////////
// PORT                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle PORT commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void PORT() {
    char *host_ip;
    unsigned int port_num;

    struct sockaddr_in dataaddr;
    int datafd;

    host_ip = convert_str_to_addr(buff, (unsigned int *) &port_num);    //comvert command

    datafd = socket(PF_INET, SOCK_STREAM, 0);
    memset(&dataaddr, 0, sizeof(dataaddr));                             //server address setting
    dataaddr.sin_family = AF_INET;
    dataaddr.sin_addr.s_addr = inet_addr(host_ip);
    dataaddr.sin_port = htons(port_num);
    
    if (connect(datafd, (const struct sockaddr *)&dataaddr, sizeof(dataaddr)) >= 0) {   //if connect success
        bzero(res_buff, RES_SIZE);
        strcpy(res_buff, "200 PORT command performed successfully.\n");
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);
    }
    else {                                                              //if connect fail
        bzero(res_buff, RES_SIZE);
        strcpy(res_buff, "550 Failed to access.\n");
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);
    }

    time(&t);
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
    write(logfp, log_buff, strlen(log_buff));       //logging
    
    read(client_fd, buff, BUF_SIZE);
    bzero(res_buff, RES_SIZE);

    time(&t);
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s [%s:%d] %s %s\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, buff);
    write(logfp, log_buff, strlen(log_buff));   //logging

    if (strncmp(buff, "NLST", 4) == 0) {
        strcpy(res_buff, "150 Opening data connection for directory list.\n");
        write(client_fd, res_buff, RES_SIZE);                       // 150
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time

        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
        write(logfp, log_buff, strlen(log_buff));       //logging

        bzero(res_buff, RES_SIZE);
        NLST();

        if (strstr(res_buff, "Error") == NULL) {
            write(datafd, res_buff, RES_SIZE);                      // ls result
            int num = strlen(res_buff);
            bzero(res_buff, RES_SIZE);

            bzero(res_buff, RES_SIZE);
            strcpy(res_buff, "226 Complete transmission.\n");
            write(client_fd, res_buff, RES_SIZE);                   // 226
            write(1, res_buff, RES_SIZE);

            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%c", ti);     //current time
            res_buff[strlen(res_buff) - 1] = '\0';
            bzero(log_buff, 10500);
            sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
            write(logfp, log_buff, strlen(log_buff));               //logging


            bzero(res_buff, RES_SIZE);
            sprintf(res_buff, "OK. %d bytes is received.\n", num);
            write(datafd, res_buff, RES_SIZE);                      // byte
            bzero(res_buff, RES_SIZE);

            bzero(log_buff, 10500);
            sprintf(log_buff, " | %d bytes\n", num);
            write(logfp, log_buff, strlen(log_buff));               //logging
        }
        else {
            bzero(res_buff, RES_SIZE);
            strcpy(res_buff, "550 Failed transmission.\n");
            write(client_fd, res_buff, RES_SIZE);                   // 550
            write(1, res_buff, RES_SIZE);

            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%c", ti);     //current time

            bzero(log_buff, 10500);
            sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
            write(logfp, log_buff, strlen(log_buff));               //logging
        }
    }
    else if (strncmp(buff, "LIST", 4) == 0) {
        strcpy(res_buff, "150 Opening data connection for directory list.\n");
        write(client_fd, res_buff, RES_SIZE);                       //data connection open command
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time

        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
        write(logfp, log_buff, strlen(log_buff));

        bzero(res_buff, RES_SIZE);
        LIST();

        if (strstr(res_buff, "Error") == NULL) {
            write(datafd, res_buff, RES_SIZE);                      // ls result
            int num = strlen(res_buff);
            bzero(res_buff, RES_SIZE);

            bzero(res_buff, RES_SIZE);
            strcpy(res_buff, "226 Complete transmission.\n");
            write(client_fd, res_buff, RES_SIZE);                   // 226
            write(1, res_buff, RES_SIZE);

            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%c", ti);     //current time
            res_buff[strlen(res_buff) - 1] = '\0';
            bzero(log_buff, 10500);
            sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
            write(logfp, log_buff, strlen(log_buff));               //logging

            bzero(res_buff, RES_SIZE);
            sprintf(res_buff, "OK. %d bytes is received.\n", num);
            write(datafd, res_buff, RES_SIZE);                      // byte
            bzero(res_buff, RES_SIZE);

            bzero(log_buff, 10500);
            sprintf(log_buff, " | %d bytes\n", num);
            write(logfp, log_buff, strlen(log_buff));               //logging
        }
        else {
            bzero(res_buff, RES_SIZE);
            strcpy(res_buff, "550 Failed transmission.\n");
            write(client_fd, res_buff, RES_SIZE);                   // 550
            write(1, res_buff, RES_SIZE);

            time(&t);
            bzero(mtime, 100);
            ti = localtime(&t);
            strftime(mtime, sizeof(mtime), "%c", ti);     //current time

            bzero(log_buff, 10500);
            sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
            write(logfp, log_buff, strlen(log_buff));               //logging
        }   
    }
    else if (strncmp(buff, "RETR", 4) == 0) {                       //RETR
        char buff_copy[BUF_SIZE];
        char* tok1 = NULL, * tok2 = NULL;
        strcpy(buff_copy, buff);

        tok2 = tok1;
        tok1 = strtok(buff_copy, " /");                             //parsing

        while (tok1) {
            tok2 = tok1;
            tok1 = strtok(NULL, " /");
        }

        if (!type) sprintf(res_buff, "150 ASCII mode Opening data connection for %s\n", tok2);  //Message is different for each mode
        else sprintf(res_buff, "150 BINARY mode Opening data connection for %s\n", tok2);
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time

        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
        write(logfp, log_buff, strlen(log_buff));       //logging

        int flag = 0;
        bzero(res_buff, RES_SIZE);
        RETR(); 
        if (strncmp(res_buff, "OK", 2) == 0) {
            write(datafd, res_buff, RES_SIZE);
            flag = 1;
        }

        bzero(res_buff, RES_SIZE);
        if (flag) sprintf(res_buff, "226 Complete transmission.\n");
        else sprintf(res_buff, "550 Failed transmission.\n");
        
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time
        res_buff[strlen(res_buff) - 1] = '\0';
        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s | %d bytes\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff, res);
        write(logfp, log_buff, strlen(log_buff));
    }
    else if (strncmp(buff, "STOR", 4) == 0) {
        char buff_copy[BUF_SIZE];
        char* tok1 = NULL, * tok2 = NULL;
        strcpy(buff_copy, buff);

        tok2 = tok1;
        tok1 = strtok(buff_copy, " /");             //parsing

        while (tok1) {
            tok2 = tok1;
            tok1 = strtok(NULL, " /");
        }

        if (!type) sprintf(res_buff, "150 ASCII mode Opening data connection for %s\n", tok2);  //Message is different for each mode
        else sprintf(res_buff, "150 BINARY mode Opening data connection for %s\n", tok2);
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time
        
        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff);
        write(logfp, log_buff, strlen(log_buff));       //logging

        int flag = 0;
        bzero(res_buff, RES_SIZE);
        STOR();
        if (strncmp(res_buff, "OK", 2) == 0) {
            write(datafd, res_buff, RES_SIZE);
            flag = 1;
        }

        bzero(res_buff, RES_SIZE);
        if (flag) sprintf(res_buff, "226 Complete transmission.\n");
        else sprintf(res_buff, "550 Failed transmission.\n");
        
        write(client_fd, res_buff, RES_SIZE);
        write(1, res_buff, RES_SIZE);

        time(&t);
        bzero(mtime, 100);
        ti = localtime(&t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time
        res_buff[strlen(res_buff) - 1] = '\0';

        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s %s | %d bytes\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name, res_buff, res);
        write(logfp, log_buff, strlen(log_buff));       //logging
    }
    close(datafd);
}

///////////////////////////////////////////////////////////////////////
// RETR                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle RETR commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void RETR() {
    char* tok = NULL;
    char* tok1 = NULL, * tok2 = NULL;
    char buff_copy[BUF_SIZE];
    int fp1, fp2;
    char buf[10000];
    char asc[10000];
    int len = 0, i = 0, j = 0;
    res = 0;
    strcpy(buff_copy, buff);

    tok = strtok(buff_copy, " ");
    tok = strtok(NULL, " ");

    if (tok == NULL) {                      //if file name is not exist
        strcpy(res_buff, "Error");
        return;
    }

    tok1 = strtok(buff, " /");
    while (tok1) {
        tok2 = tok1;
        tok1 = strtok(NULL, " /");
    }
    char filepath[100];

    sprintf(filepath, "%s/%s", clidir, tok2);   // address setting
    fp1 = open(tok, O_RDONLY, MODE);
    if (fp1 < 0) {                          //can't open file 1
        strcpy(res_buff, "Error");
        return;
    }
    if (access(filepath, F_OK) == 0) {
        strcpy(res_buff, "Error");
        return;
    }
    fp2 = open(filepath, FLAGS, MODE);

    len = read(fp1, buf, 10000);
    while (len) {
        if (type) {
            res += len;
            write(fp2, buf, len);       //binary
        }
        else {  
            i = 0, j = 0;               //ascii
            while (buf[i] != '\0') {
                if (buf[i] != '\r') {
                    asc[j] = buf[i];
                    j++;
                }
                i++;
            }
            res += j;
            write(fp2, asc, j);
        }
        len = read(fp1, buf, 10000);
    }
    if (res != 0) res--;
    sprintf(res_buff, "OK. %d bytes is received.\n", res);
    close(fp1);
    close(fp2);
    
}

///////////////////////////////////////////////////////////////////////
// STOR                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle STOR commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void STOR() {
    char* tok = NULL;
    char* tok1 = NULL, * tok2 = NULL;
    char buff_copy[BUF_SIZE];
    int fp1, fp2;
    char buf[10000];
    char asc[10000];
    int len = 0, i = 0, j = 0;
    res = 0;

    strcpy(buff_copy, buff);

    tok = strtok(buff_copy, " ");
    tok = strtok(NULL, " ");

    if (tok == NULL) {
        strcpy(res_buff, "Error");          //if file name is not exist
        return;
    }

    tok1 = strtok(buff, " /");
    while (tok1) {
        tok2 = tok1;
        tok1 = strtok(NULL, " /");
    }
    
    char filepath[100];
    if (tok[0] != '/') {                    //address setting
        sprintf(filepath, "%s/%s", clidir, tok2);
    }
    else sprintf(filepath, "%s", tok);

    fp1 = open(filepath, O_RDONLY, MODE);
    if (fp1 < 0) {                          //file 1 can't open
        strcpy(res_buff, "Error");
        return;
    }
    if (access(tok2, F_OK) == 0) {
        strcpy(res_buff, "Error");
        return;
    }
    fp2 = open(tok2, FLAGS, MODE);

    len = read(fp1, buf, 10000);
    while (len) {
        if (type) {
            res += len;
            write(fp2, buf, len);       //binary
        }
        else {  
            i = 0, j = 0;               //ascii
            while (buf[i] != '\0') {
                if (buf[i] != '\r') {
                    asc[j] = buf[i];
                    j++;
                }
                i++;
            }
            res += j;
            write(fp2, asc, j);
        }
        len = read(fp1, buf, 10000);
    }
    if (res != 0) res--;
    sprintf(res_buff, "OK. %d bytes is sent.\n", res);
    close(fp1);
    close(fp2);
}

///////////////////////////////////////////////////////////////////////
// TYPE                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle TYPE commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void TYPE() {
    char* tok;

    tok = strtok(buff, " ");
    tok = strtok(NULL, " ");                            // parsing

    if (tok[0] == 'I') {
        strcpy(res_buff, "201 Type set to I.\n");       // Binary
        type = 1;
    }
    else if (tok[0] == 'A') {
        strcpy(res_buff, "201 Type set to A.\n");       // Ascii
        type = 0;
    }
    else {
        strcpy(res_buff, "502 Type doesn't set.\n");    // Error Message
    }
}

///////////////////////////////////////////////////////////////////////
// USER                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle USER commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void USER() {
    FILE *fp;
    fp = fopen("passwd", "r");                  // file open
    char* tok;

    tok = strtok(buff, " ");
    tok = strtok(NULL, " ");

    while ((pw = fgetpwent(fp)) != NULL) {      // get passwd
        if (!strcmp(tok, pw->pw_name)) {     // compare
            fclose(fp);
            strcpy(res_buff, "331 Password required for sslab.\n");       //Print success message
            return;
        }
    }
    if (att == 3) {
        strcpy(res_buff, "530 Failed to log-in\n");       //Print error message
    }
    else {
        strcpy(res_buff, "430 Invalid username or password.\n");
        att++;
    }
    time(&t);
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s [%s:%d] %s LOG_FAIL\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name);
    write(logfp, log_buff, strlen(log_buff));
    fclose(fp);                                 // file close
    return;
}

///////////////////////////////////////////////////////////////////////
// PASS                                                              //
// ================================================================= //
// Input:                                                            //
//                                                                   //
// Output:                                                           //
//                                                                   //
// Purpose:                                                          //
//         Functions that handle PASS commands                       //
//                                                                   //
///////////////////////////////////////////////////////////////////////

void PASS() {
    char* tok;

    tok = strtok(buff, " ");
    tok = strtok(NULL, " ");

    if (!strcmp(tok, pw->pw_passwd)) {
        sprintf(res_buff, "230 User %s logged in.\n", pw->pw_name);     //Print success message
        att = 0;

        time(&log_in_t);
        bzero(mtime, 100);
        ti = localtime(&log_in_t);
        strftime(mtime, sizeof(mtime), "%c", ti);     //current time

        bzero(log_buff, 10500);
        sprintf(log_buff, "%s [%s:%d] %s LOG_IN\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name);
        write(logfp, log_buff, strlen(log_buff));

        return;
    }
    else if (att == 3) {
        strcpy(res_buff, "530 Failed to log-in\n");       //Print error message
    }
    else {
        strcpy(res_buff, "430 Invalid username or password.\n");       //Print error message
    }
    time(&t);
    bzero(mtime, 100);
    ti = localtime(&t);
    strftime(mtime, sizeof(mtime), "%c", ti);     //current time

    bzero(log_buff, 10500);
    sprintf(log_buff, "%s [%s:%d] %s LOG_FAIL\n", mtime, inet_ntoa(client_addr.sin_addr), client_addr.sin_port, userpw->pw_name);
    write(logfp, log_buff, strlen(log_buff));
}
