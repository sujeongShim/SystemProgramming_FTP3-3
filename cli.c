///////////////////////////////////////////////////////////////////////
// File Name : cli.c                                                 //
// Date : 2024/06/06                                                 //
// OS : Ubuntu 20.04.6 LTS 64bits                                    //
//                                                                   //
// Author : Kim Jae Yong                                             //
// Student ID : 2022202088                                           //
// ----------------------------------------------------------------- //
// Title : System Programming Assignment #3-3 ( ftp server )         //
// Description : ...                                                 //
///////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <pwd.h>
#include <time.h>

#define BUF_SIZE 1024
#define RCV_SIZE 10001

char buff[BUF_SIZE], rcv_buff[RCV_SIZE], cmd_buff[BUF_SIZE];

int conv_cmd(char* buff, char* cmd_buff);
char* convert_addr_to_str(unsigned long ip_addr, unsigned int port);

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
//        establishes a server connection to handle file and         //
//        user commands, continually processes user input            //
//        until a "QUIT" command is received                         //
//                                                                   //
///////////////////////////////////////////////////////////////////////

int main(int argc, char *argv[]) 
{
    char* hostport;

    int n;
    int len;
    struct sockaddr_in serv_addr;
    int ctrl_sock;
    struct sockaddr_in data_addr, temp_addr;
    int serverfd, tempfd, datafd, datalen;
    
    
    srand(time(NULL));
    ctrl_sock = socket(AF_INET, SOCK_STREAM, 0);
    
    memset(&buff, 0, sizeof(buff));
    memset(&serv_addr, 0, sizeof(serv_addr)); 
              
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = inet_addr(argv[1]);
    serv_addr.sin_port = htons(atoi(argv[2]));

    connect(ctrl_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
    
    write(1, "Connected to sswlab.kw.ac.kr.\n", 30);

    bzero(cmd_buff, BUF_SIZE);
    getcwd(cmd_buff, BUF_SIZE);                                 //send current directory
    write(ctrl_sock, cmd_buff, BUF_SIZE);

    read(ctrl_sock, rcv_buff, RCV_SIZE);
    write(1, rcv_buff, RCV_SIZE);

    if (strncmp(rcv_buff, "550", 3) == 0) 
    {   
        close(ctrl_sock);
        return 0;
    }

    char user[20], *passwd; 
    int success = 0;

    bzero(user, 20);       //buffer clear

    while(1) {
        bzero(buff, BUF_SIZE);
        printf("Name : ");                  // ID
        scanf("%s", user);

        sprintf(buff, "USER %s", user);
        write(ctrl_sock, buff, BUF_SIZE);

        bzero(rcv_buff, RCV_SIZE);               // buffer clear
        n = read(ctrl_sock, rcv_buff, RCV_SIZE);    // read at server

        write(1, rcv_buff, RCV_SIZE);
        if (strncmp(rcv_buff, "430", 3) == 0) continue;
        else if (strncmp(rcv_buff, "530", 3) == 0) break;
        
        bzero(buff, BUF_SIZE);
        passwd = getpass("Password: ");   // Password

        sprintf(buff, "PASS %s", passwd);
        write(ctrl_sock, buff, BUF_SIZE);

        bzero(rcv_buff, RCV_SIZE);               // buffer clear
        n = read(ctrl_sock, rcv_buff, RCV_SIZE);    // read at server

        write(1, rcv_buff, RCV_SIZE);
        if (strncmp(rcv_buff, "430", 3) == 0) continue;
        else if (strncmp(rcv_buff, "530", 3) == 0) break;
        else if (strncmp(rcv_buff, "230", 3) == 0) 
        {
            success = 1;
            break;
        }
        
    } 
    
    if (!success) return 0;

    while(1) {  
        write(1, "> ", 2);                               
        bzero(buff, BUF_SIZE);
        bzero(cmd_buff, BUF_SIZE);
        bzero(rcv_buff, RCV_SIZE);

        len = read(0, buff, BUF_SIZE);                      //input command
        conv_cmd(buff, cmd_buff);
        if (strncmp(cmd_buff, "RNFR", 4) == 0) {            //if rename
            char cmd_buff2[BUF_SIZE];
            bzero(cmd_buff2, BUF_SIZE);
            int i = 0, j = 0, cnt = 0;
            while (cmd_buff[i] != ' ') {
                i++;
            }
            i++;
            while (cmd_buff[i] != ' ') {
                i++;
            }
            i++;
            
            while (cmd_buff[i] != '\0') {                   //Change the command to two
                cmd_buff2[j] = cmd_buff[i];
                cmd_buff[i] = '\0';
                i++;
                j++;
            }
            cmd_buff2[j] = cmd_buff[i];

            write(ctrl_sock, cmd_buff, BUF_SIZE);
            read(ctrl_sock, rcv_buff, RCV_SIZE);
            write(1, rcv_buff, RCV_SIZE);                   //print result
            if (strncmp(rcv_buff, "350", 3) == 0) {
                write(ctrl_sock, cmd_buff2, BUF_SIZE);
                read(ctrl_sock, rcv_buff, RCV_SIZE);
                write(1, rcv_buff, RCV_SIZE);                   //print result
            }
            continue;
        }
        else if (strncmp(cmd_buff, "NLST", 4) == 0 || strncmp(cmd_buff, "LIST", 4) == 0 
            || strncmp(cmd_buff, "RETR", 4) == 0 || strncmp(cmd_buff, "STOR", 4) == 0) {
            int lower_bound = 10001;
            int upper_bound = 60000;
            int random_number = lower_bound + rand() % (upper_bound - lower_bound + 1); //random address

            bzero((char*)&temp_addr, sizeof(temp_addr));                  //fill '\0'
            temp_addr.sin_family = AF_INET;
            temp_addr.sin_addr.s_addr = inet_addr(argv[1]);          //address setting
            temp_addr.sin_port = htons(random_number);

            tempfd = socket(PF_INET, SOCK_STREAM, 0);
            bind(tempfd, (struct sockaddr*) &temp_addr, sizeof(temp_addr));                   // data connection setting
            listen(tempfd, 5);
            datalen = sizeof(data_addr);

            hostport = convert_addr_to_str(temp_addr.sin_addr.s_addr, temp_addr.sin_port);
            write(ctrl_sock, hostport, BUF_SIZE);

            datafd = accept(tempfd, (struct sockaddr *) &data_addr, &datalen);
            
            read(ctrl_sock, rcv_buff, RCV_SIZE);
            write(1, rcv_buff, RCV_SIZE);               //200

            write(ctrl_sock, cmd_buff, BUF_SIZE);          //command

            read(ctrl_sock, rcv_buff, RCV_SIZE);           //150
            write(1, rcv_buff, RCV_SIZE);
            
            if (strncmp(rcv_buff, "150", 3) == 0) {   
                if (strncmp(cmd_buff, "NLST", 4) == 0 || strncmp(cmd_buff, "LIST", 4) == 0) {
                    read(datafd, rcv_buff, RCV_SIZE);           //ls result
                    if (strncmp(rcv_buff, "150", 3) != 0) write(1, rcv_buff, RCV_SIZE);
                }
                    
                read(ctrl_sock, rcv_buff, RCV_SIZE);               //226
                write(1, rcv_buff, RCV_SIZE);

                if (strncmp(rcv_buff, "226", 3) == 0) {
                    read(datafd, rcv_buff, RCV_SIZE);           //byte
                    write(1, rcv_buff, RCV_SIZE);
                }
            }

            free(hostport);
            close(datafd);
            close(tempfd);
            continue;
        }
        write(ctrl_sock, cmd_buff, BUF_SIZE);
        read(ctrl_sock, rcv_buff, RCV_SIZE);

        if (strncmp(rcv_buff, "221", 3) == 0) {                    //if command is "QUIT"
            write(1, rcv_buff, RCV_SIZE);                  //print result
            break;
        }
        write(1, rcv_buff, RCV_SIZE);                   //print result
    }
    close(ctrl_sock);
    return 0;
}

///////////////////////////////////////////////////////////////////////
// convert_addr_to_str                                               //
// ================================================================= //
// Input:                                                            //
//        unsigned long ip_addr -> IP Address to convert             //
//        unsigned int port -> port number to convert                //
//                                                                   //
// Output:                                                           //
//        char* -> Converted string                                  //
// Purpose:                                                          //
//        Convert IP address and port number to FTP PORT command format                        //
//                                                                   //
///////////////////////////////////////////////////////////////////////

char* convert_addr_to_str(unsigned long ip_addr, unsigned int port) {
    unsigned char *ip;
    char *addr;

    int upper_port;
    int lower_port;

    addr = (char*)malloc(50);

    if(addr == NULL)
    {
        return NULL;
    }

    ip = (unsigned char*)&ip_addr;

    upper_port = port / 256;
    lower_port = port % 256;

    sprintf(addr,"%d,%d,%d,%d,%d,%d",ip[0],ip[1],ip[2],ip[3],upper_port,lower_port);

    return addr;
}

///////////////////////////////////////////////////////////////////////
// conv_cmd                                                          //
// ================================================================= //
// Input:                                                            //
//        char* buff -> client input                                 //
//        char* cmd_buff -> send to server                           //
//                                                                   //
// Output:                                                           //
//         1 -> Exit Program Successfully                            //
//         -1 -> Exit Program Unsuccessfully                         //
//                                                                   //
// Purpose:                                                          //
//         convert the linux command to FTP command                  //
//                                                                   //
///////////////////////////////////////////////////////////////////////

int conv_cmd(char* buff, char* cmd_buff){
    if(buff[0] == 'l' && buff[1] == 's') 
    {      //NLST
        int index = 2, aflag = 0, lflag = 0, eflag = 0, op = 0;
        
        while (buff[index] != '\n') 
        {                           //option parsing
            if (buff[index - 1] != '-' && buff[index] == ' ') op = 0;
            else if (buff[index] == '-') op = 1;
            else if (op == 1 && buff[index] == 'a') aflag = 1;
            else if (op == 1 && buff[index] == 'l') lflag = 1;
            else if (op == 1) eflag = 1;
            index++;
        }


        if (buff[index - 1] == '-') {
            strcpy(cmd_buff, "NLST ........");
            return -1;
        }
                          //When the last letter is -
        if (eflag) 
        {
            strcpy(cmd_buff, "NLST ........");
            return -1;
        }
        else if (aflag && lflag) strcpy(cmd_buff, "NLST -al");
        else if (aflag) strcpy(cmd_buff, "NLST -a");
        else if (lflag) strcpy(cmd_buff, "NLST -l");
        else strcpy(cmd_buff, "NLST");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                if (flag == 1) {
                    eflag = 1;          //if two or more arguments
                    break;
                }
                flag = 1;
                strcpy(path, temp);
            }
            temp = strtok(NULL, " \n");
        }
        if (eflag) {
            strcpy(cmd_buff, "NLST ........");
            return -1;
        }
        else if (flag) {
            strcat(cmd_buff, " ");
            strcat(cmd_buff, path);
        }
    }
    else if (strncmp(buff, "dir", 3) == 0) {
        int index = 3;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "LIST ........");
                return -1;
            }
            index++;
        }
        strcpy(cmd_buff, "LIST");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                if (flag == 1) {        //if two or more arguments
                    strcpy(cmd_buff, "LIST ........");
                    return -1;
                }
                flag = 1;
                strcpy(path, temp);
            }
            temp = strtok(NULL, " \n");
        }
        if (flag) {
            strcat(cmd_buff, " ");
            strcat(cmd_buff, path);
        }

    }
    else if (strcmp(buff, "pwd\n") == 0) 
    {
        strcpy(cmd_buff, "PWD");
    }
    else if (strncmp(buff, "cd", 2) == 0) 
    {
        int index = 2;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                if (flag == 1) {        //if two or more arguments
                    strcpy(cmd_buff, "1");
                    return -1;
                }
                flag = 1;
                if (strcmp(temp, "..") == 0) {
                    strcpy(cmd_buff, "CDUP");
                }
                else {
                    strcpy(cmd_buff, "CWD ");
                    strcat(cmd_buff, temp);
                }
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "mkdir", 5) == 0) {
        int index = 5;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }
        strcpy(cmd_buff, "MKD");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                strcat(cmd_buff, temp);
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "delete", 6) == 0) {
        int index = 6;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }
        strcpy(cmd_buff, "DELE");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                strcat(cmd_buff, temp);
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "rmdir", 5) == 0) {
        int index = 5;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }
        strcpy(cmd_buff, "RMD");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                strcat(cmd_buff, temp);
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "rename", 6) == 0) {
        int index = 6;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }

        strcpy(cmd_buff, "RNFR");

        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            strcat(cmd_buff, " ");
            strcat(cmd_buff, temp);
            if (flag == 0) strcat(cmd_buff, " RNTO");
            flag++;        
            temp = strtok(NULL, " \n");
        }
        if (flag != 2) {
            strcpy(cmd_buff, "3");
            return -1;
        }
    }
    else if (strncmp(buff, "quit", 4) == 0) {    //QUIT
        int index = 4;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }
        strcpy(cmd_buff, "QUIT");
    }
    else if (strncmp(buff, "get", 3) == 0) {
        int index = 3;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }

        strcpy(cmd_buff, "RETR");
        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (flag == 1) {        //if two or more arguments
                strcpy(cmd_buff, "1");
                return -1;
            }

            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                strcat(cmd_buff, temp);
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "put", 3) == 0) {
        int index = 3;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }

        strcpy(cmd_buff, "STOR");
        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (flag == 1) {        //if two or more arguments
                strcpy(cmd_buff, "1");
                return -1;
            }
            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                strcat(cmd_buff, temp);
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "type", 4) == 0) {
        int index = 4;
        while (buff[index] != '\n') {                           //option parsing
            if (buff[index] == '-') {
                strcpy(cmd_buff, "0");
                return -1;
            }
            index++;
        }

        strcpy(cmd_buff, "TYPE");
        char path[100], *temp;
        int flag = 0;
        temp = strtok(buff, " \n");
        temp = strtok(NULL, " \n");

        while (temp != NULL) {          //Check if argument has been entered
            if (flag == 1) {        //if two or more arguments
                strcpy(cmd_buff, "1");
                return -1;
            }
            if (temp[0] != '-') {
                strcat(cmd_buff, " ");
                if (strcmp(temp, "ascii") == 0) strcat(cmd_buff, "A");
                else if (strcmp(temp, "binary") == 0) strcat(cmd_buff, "I");
                else {
                    strcpy(cmd_buff, "5");
                    return -1;
                }
                flag = 1;
            }
            temp = strtok(NULL, " \n");
        }
        if (!flag) {
            strcpy(cmd_buff, "2");
            return -1;
        }
    }
    else if (strncmp(buff, "bin", 3) == 0) {
        strcpy(cmd_buff, "TYPE I");
    }
    else if (strncmp(buff, "ascii", 5) == 0) {
        strcpy(cmd_buff, "TYPE A");
    }
    else {
        strcpy(cmd_buff, "4 ");
        strcat(cmd_buff, buff);
        return -1;
    }
    return 1;
}

void process_result(char* buff)
{
    write(1, buff, strlen(buff));
    if (buff[strlen(buff)-1] != '\n')
        write(1, "\n", 1);
}