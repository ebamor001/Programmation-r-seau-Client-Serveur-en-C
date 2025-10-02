#include "file_exchange_commands.h"
#include "common.h"       
#include "msg_struct.h"    
#include "client_list.h"   
#include <stdio.h>         
#include <string.h>       
#include <dirent.h>       
#include <unistd.h>        

void save_to_history(const char* login1, const char* login2, char* buff, int is_broadcast, int is_sender){
    FILE* f;
    char file_name[256];   
    snprintf(file_name, sizeof(file_name), ".resa1/history/%s.log", login1);
    f=fopen(file_name,"a");
    if (f==NULL){
        perror("fopen");
        return;
    }// if the user1 is the sender, we keep the right order
    if (is_sender){
        if (is_broadcast){
            fprintf(f,"[%s] -> [all] : %s\n", login1, buff);
        }   
        else {
            fprintf(f,"[%s] -> [%s] : %s\n", login1, login2, buff);
        }
    }// if not we reverse it
    if (!is_sender){
        fprintf(f,"[%s] -> [%s] : %s\n", login2, login1, buff);
    }
    fclose(f);
}

void send_user_history(int sockfd, const char* login){
    char file_name[256];
    snprintf(file_name, sizeof(file_name), ".resa1/history/%s.log", login);
    FILE* f=fopen(file_name,"a+");
    if (f==NULL){
        perror("fopen");
        return;
    }
    while (!feof(f)){
        char line[1000]; // assuming a line won't exceed 999 characters
        if (fgets(line, sizeof(line), f) != NULL) {
            struct message msg;
            memset(&msg, 0, sizeof(msg));
            prepare_msgstruct(&msg, HISTORY_SEND, "server", NULL, strlen(line));
            write_all(sockfd, (char*)&msg, sizeof(msg));
            write_all(sockfd, line, msg.pld_len);
        }
    }
    fclose(f);
}

void handle_sendfile_request(int sockfd, struct message *msgstruct, int *closed) {
    char filename[INFOS_LEN];
    strncpy(filename, msgstruct->infos, INFOS_LEN - 1);
    filename[INFOS_LEN - 1] = '\0';
    
    // Create the destination path
    char filepath[INFOS_LEN + 20]; // extra space for directory path
    snprintf(filepath, sizeof(filepath), ".resa1/files/%s", filename);
    
    //send the file in chunks
    int ret = recv_file_chunks(sockfd, filepath, msgstruct->pld_len, closed);
    if (*closed) {
        return;
    }
    if (ret == -1) {
        // error receiving file, send error message to client
        char error_msg[MSG_LEN];
        snprintf(error_msg, sizeof(error_msg), "[Server] : Error receiving file %s\n", filename);
        send_server_error(sockfd, msgstruct, error_msg);
        return;
    }
    // send a success message if the file loaded successfully
    char success_msg[MSG_LEN];
    snprintf(success_msg, sizeof(success_msg), "[Server] : File %s uploaded successfully\n", filename);
    
    struct message server_response;
    memset(&server_response, 0, sizeof(server_response));
    prepare_msgstruct(&server_response, FILE_ACK, "server", success_msg, 0);
    write_all(sockfd, (char*)&server_response, sizeof(server_response));
}

void handle_listfiles_request(int sockfd, struct message *msgstruct) {
    DIR *d = opendir(".resa1/files");
    if (!d) {
        char err[MSG_LEN];
        snprintf(err, sizeof(err), "[Server] : Could not open files directory.\n");
        send_server_error(sockfd, msgstruct, err);
        return;
    }

    char filelist[MSG_LEN] = "[Server] : Available files:\n";
    struct dirent *dir;
    while ((dir = readdir(d)) != NULL) {
        if (dir->d_type == DT_REG) { // regular file
            strcat(filelist, "- ");
            strcat(filelist, dir->d_name);
            strcat(filelist, "\n");
        }
    }
    closedir(d);

    prepare_msgstruct(msgstruct, FILE_LIST, "server", NULL, strlen(filelist));
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    write_all(sockfd, filelist, msgstruct->pld_len);
}

void handle_getfile_request(int sockfd, struct message *msgstruct, int *closed) {
    char filepath[512];
    snprintf(filepath, sizeof(filepath), ".resa1/files/%s", msgstruct->infos);

    FILE* f = fopen(filepath, "rb");
    if (!f) {
        char err[MSG_LEN];
        snprintf(err, sizeof(err), "[Server] : File %s not found.\n", msgstruct->infos);
        send_server_error(sockfd, msgstruct, err);
        return;
    }

    // calculer la taille
    fseek(f, 0, SEEK_END);
    long filesize = ftell(f);
    fseek(f, 0, SEEK_SET);

    struct message response;
    memset(&response, 0, sizeof(response));
    prepare_msgstruct(&response, FILE_DOWNLOAD, "server", msgstruct->infos, filesize);
    write_all(sockfd, (char*)&response, sizeof(response));

    // envoyer le fichier en chunks
    char buffer[CHUNK_SIZE];
    size_t n;
    while ((n = fread(buffer, 1, CHUNK_SIZE, f)) > 0) {
        write_all(sockfd, buffer, n);
    }

    fclose(f);
}

void handle_file_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed , int response){
    int dest_fd = find_client_by_nick(client_list, msgstruct->infos);
    if (dest_fd == -1) {
        //if there is a payload we need to read it to clear the socket else its gonna fuck everything up
        char buffer[msgstruct->pld_len];
        read_all(sockfd, buffer, msgstruct->pld_len, closed);
        if (*closed) return; // the client closed the connection 

        char err[MSG_LEN];
        snprintf(err, sizeof(err), "[Server] : User %s not found.\n", msgstruct->infos);
        send_server_error(sockfd, msgstruct, err);
        return;
    }
    
    
    // forward the file request to the destination client
    struct message forward_msg;
    memset(&forward_msg, 0, sizeof(forward_msg));
    //response ==0 for file_request , ==1 for file_accept and ==2 for file_reject
    if (response == 0 || response == 2) {
        //read the payload containing the filename
        char filename[msgstruct->pld_len+1]; //contains filename + port if accepted , the +1 for the \0
        read_all(sockfd, filename, msgstruct->pld_len, closed);
        filename[msgstruct->pld_len] = '\0'; 
        if (*closed) return; // the client closed the connection
        forward_msg.type = (response == 0) ? FILE_REQUEST : FILE_REJECT;
        forward_msg.pld_len = 0; //the filename in infos
        strncpy(forward_msg.nick_sender, msgstruct->nick_sender, NICK_LEN - 1);
        strncpy(forward_msg.infos, filename, INFOS_LEN - 1);
        write_all(dest_fd, (char*)&forward_msg, sizeof(forward_msg));
    }
    else if (response == 1) {
        //read the payload containing port+filename
        char filename_and_port[msgstruct->pld_len +1]; 
        read_all(sockfd, filename_and_port, msgstruct->pld_len, closed);
        filename_and_port[msgstruct->pld_len] = '\0';
        if (*closed) return; // the client closed the connection

        //add the adress ip for the destination client to connect to the sender
        Client* receiver = find_client(client_list, dest_fd);
        char ipstr[INET6_ADDRSTRLEN];
        strncpy(ipstr, receiver->ip, INET6_ADDRSTRLEN);

        // forward the FILE_ACCEPT message to the destination client with "filename:ip:port" in infos
        snprintf(forward_msg.infos, INFOS_LEN, "[%s]:%s",  ipstr, filename_and_port); // "ip:port:filename"
        char infos_copy[INFOS_LEN];
        strncpy(infos_copy, forward_msg.infos, INFOS_LEN - 1);
        prepare_msgstruct(&forward_msg, FILE_ACCEPT, msgstruct->nick_sender, infos_copy, 0);
        write_all(dest_fd, (char*)&forward_msg, sizeof(forward_msg));
    }    
    
}

