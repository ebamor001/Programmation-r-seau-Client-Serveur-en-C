#ifndef FILE_EXCHANGE_COMMANDS_H
#define FILE_EXCHANGE_COMMANDS_H
#include "msg_struct.h"   
#include "client_list.h"
#include "server_commands.h"

void save_to_history(const char* login1, const char* login2, char* buff, int is_broadcast, int is_sender);

void send_user_history(int sockfd, const char* login);

void handle_sendfile_request(int sockfd, struct message *msgstruct, int *closed); 

void handle_listfiles_request(int sockfd, struct message *msgstruct);

void handle_getfile_request(int sockfd, struct message *msgstruct, int *closed);

void handle_file_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed , int response);

#endif