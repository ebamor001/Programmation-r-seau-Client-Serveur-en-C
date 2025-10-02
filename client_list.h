#ifndef CLIENT_LIST_H
#define CLIENT_LIST_H

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "msg_struct.h"   // to use NICK_LEN
#include <time.h>
#include "common.h"

// Definition of the Client structure and linked list operations
typedef struct Client {
    int fd;                   
    char ip[INET6_ADDRSTRLEN];   
    int port;                // in network byte order
    char nick_sender[NICK_LEN];
    char login[NICK_LEN]; 
    struct Client *next;     // pointer to the next client
    time_t connect_time; 
} Client;

// Structure to store login and password for clients that have logged in during the server's lifetime (if the server restarts, this list is sadly lost)
typedef struct Logged_in_clients {
    char login[NICK_LEN];
    char password[MSG_LEN];
    struct Logged_in_clients *next;
} Logged_in_clients;


Client* add_client(Client *liste, int fd, const char *ip, int port, const char * nick_sender);
Client* find_client(Client *list, int fd);
int find_client_by_nick(Client *list, const char * nick); // returns fd if found, -1 otherwise
Client* redefine_nickname(Client *liste, int fd, const char * new_nick);
Client* delete_client(Client *liste, int fd);

int nickname_exists(Client *liste, const char * nick);

void set_login(Client *liste, int fd, const char * login);
int client_has_login(Client *liste, int fd);
int login_already_exists(Logged_in_clients *liste, const char * login);
int verify_password(Logged_in_clients *liste,  const char * login ,const char *password);

Logged_in_clients* add_logged_in_client(Logged_in_clients *liste, const char * login, const char * password);

int nickname_logged_in(Logged_in_clients *client_list, const char * login);

void handle_file_banned_users_db(Logged_in_clients **banned_clients, FILE * file);
void handle_file_users_db(Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, FILE * file);

void delete_logged_in_client(Logged_in_clients **liste, const char *login);


void display_clients(Client *liste);
void free_clients(Client *liste);
void free_logged_in_clients(Logged_in_clients *liste);


#endif
