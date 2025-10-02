#ifndef SERVER_COMMANDS_H
#define SERVER_COMMANDS_H

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "msg_struct.h"   // to use NICK_LEN et INFOS_LEN
#include "client_list.h"
#include <time.h>

//handling client connections and events
void send_server_error(int sockfd, struct message *msgstruct, const char *msg);

int handle_no_login(int sockfd, Client **client_list, struct message *msgstruct, int * closed);

void login_ok(int sockfd, struct message *msgstruct, Client **client_list);
void login_fail(int sockfd, struct message *msgstruct);
void handle_login_request(int sockfd, Logged_in_clients ** logged_in_clients, Logged_in_clients **banned_clients, Client **client_list, struct message *msgstruct, FILE * file);

void handle_newnick_request(int sockfd, Client **client_list, struct message *msgstruct);

void handle_whois_request(int sockfd, Client *client_list, struct message *msgstruct);

void handle_who_request(int sockfd, Client *client_list, struct message *msgstruct);

void handle_msgall_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed);

void handle_msg_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed);

void handle_echo_request(int sockfd, struct message *msgstruct, int * quit, int * closed);

void handle_ban_request(int sockfd, Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, Client **client_list, struct message *msgstruct , FILE * file_banned);

void handle_quit_request(int sockfd, Client **client_list, struct message *msgstruct);


#endif



		
		
			