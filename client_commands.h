#ifndef CLIENT_COMMANDS_H
#define CLIENT_COMMANDS_H

#include "msg_struct.h"

int validity_of_nickname(const char *nickname);
int handle_client_command(const char *input, struct message *msgstruct, char *current_nickname,char * message_to_send);
int handle_server_response(int sockfd, char *current_nickname);
#endif
