#include "client_list.h"
#include <string.h>

int nickname_exists(Client *liste, const char * nick) {
    Client *curr = liste;
    while (curr != NULL) {
        if (strcmp(curr->nick_sender, nick) == 0) {
            return 1; // nickname found
        }
        curr = curr->next;
    }
    return 0; // nickname not found
}
Client* add_client(Client *liste, int fd, const char *ip, int port, const char * nick_sender) {
    Client *nouveau = malloc(sizeof(Client));
    if (!nouveau) {
        perror("malloc");
        return liste;
    }
    nouveau->fd = fd;
    int len = sizeof(nouveau->ip);
    strncpy(nouveau->ip, ip, len - 1);
    nouveau->ip[len - 1] = '\0';
    nouveau->port = port;
    nouveau->nick_sender[0] = '\0'; //not defined yet
    nouveau->login[0] = '\0';   // login not set yet
    nouveau->next = liste;
    time(&nouveau->connect_time);
    return nouveau;
}

Client* delete_client(Client *liste, int fd) {
    Client *prev = NULL, *curr = liste;
    while (curr != NULL) {
        if (curr->fd == fd) {
            if (prev != NULL) { 
                prev->next = curr->next;  // bypass the current client
            } else {
                liste = curr->next; // update head 
            }
            close(curr->fd); 
            free(curr);
            
            return liste;
        }
        prev = curr; // move prev to current
        curr = curr->next; // move to next client
    }
    printf("Client with fd %d not found\n", fd);
    return liste;
}

Client *find_client(Client *list, int fd) {
    Client *curr = list;
    while (curr != NULL) {
        if (curr->fd == fd) return curr;
        curr = curr->next;
    }
    return NULL;
}
int find_client_by_nick(Client *list, const char * nick) {
    Client *curr = list;
    while (curr != NULL) {
        if (strcmp(curr->nick_sender, nick) == 0) return curr->fd;
        curr = curr->next;
    }
    return -1; // not found
}

Client* redefine_nickname(Client *liste, int fd, const char * new_nick) {
    Client *curr = liste;
    while (curr != NULL) {
        if (curr->fd == fd) {
            strncpy(curr->nick_sender, new_nick, NICK_LEN - 1);
            curr->nick_sender[NICK_LEN - 1] = '\0'; 
            return liste;
        }
        curr = curr->next;
    }
    printf("Client with fd %d not found for nickname change\n", fd);
    return liste;
}
void set_login(Client *liste, int fd, const char * login) {
    Client *curr = liste;
    while (curr != NULL) {
        if (curr->fd == fd) {
            strncpy(curr->login, login, NICK_LEN - 1);
            curr->login[NICK_LEN - 1] = '\0'; 
            return;
        }
        curr = curr->next;
    }
    printf("Client with fd %d not found for setting login\n", fd);
}

int client_has_login(Client *liste, int fd) {
    Client *curr = liste;
    while (curr != NULL) {
        if (curr->fd == fd) {
            return curr->login[0] != '\0'; // return 1 if login exists, 0 otherwise
        }
        curr = curr->next;
    }
    return 0; // client not found
}
int login_already_exists(Logged_in_clients *liste, const char * login) {
    Logged_in_clients *curr = liste;
    while (curr != NULL) {
        if (strcmp(curr->login, login) == 0) {
            return 1; // login found
        }
        curr = curr->next;
    }
    return 0; // login not found
}

int verify_password(Logged_in_clients *liste, const char * login ,const char *password) {
    Logged_in_clients *curr = liste;
    while (curr != NULL) {
        if (strcmp(curr->login, login) == 0) {
            return strcmp(curr->password, password) == 0; // return 1 if password matches, 0 otherwise
        }
        curr = curr->next;
    }
    return 0; // client not found
}

int nickname_logged_in(Logged_in_clients *client_list, const char * login) {
    Logged_in_clients *curr = client_list;
    while (curr != NULL) {
        if (strcmp(curr->login, login) == 0) {
            return 1;
        }
        curr = curr->next;
    }
    return 0; // login not found in the database of logins
}
Logged_in_clients* add_logged_in_client(Logged_in_clients *liste, const char * login, const char * password){
    Logged_in_clients *nouveau = malloc(sizeof(Logged_in_clients));
    if (!nouveau) {
        perror("malloc");
        return liste;
    }
    strncpy(nouveau->login, login, NICK_LEN - 1);
    nouveau->login[NICK_LEN - 1] = '\0';
    strncpy(nouveau->password, password, MSG_LEN - 1);
    nouveau->password[MSG_LEN - 1] = '\0';
    nouveau->next = liste;
    liste = nouveau;
    return liste;
}
void delete_logged_in_client(Logged_in_clients **liste, const char *login) {
    Logged_in_clients *prev = NULL, *curr = *liste;
    while (curr != NULL) {
        if (strcmp(curr->login, login) == 0) {
            if (prev != NULL) { 
                prev->next = curr->next;  // bypass the current
            } else {
                *liste = curr->next; // update head 
            }
            free(curr);
            return;
        }
        prev = curr; // move prev to current
        curr = curr->next; // move to next
    }
}

void handle_file_banned_users_db(Logged_in_clients **banned_clients, FILE * file) {
    char line[NICK_LEN + MSG_LEN + 2]; //+2 for ':' and '\n'
    while (fgets(line, sizeof(line), file)) {
        char login[NICK_LEN], password[MSG_LEN];
        if (sscanf(line, "%127[^:]:%1023s", login, password) == 2) {
            *banned_clients = add_logged_in_client(*banned_clients, login, password);
        }
    }
}

void handle_file_users_db(Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, FILE * file) {
    //users.db cotains all users, including banned ones so we should delete from the logged_in_clients list those that are in the banned_clients list
    char line[NICK_LEN + MSG_LEN + 2]; //+2 for ':' and '\n'
    while (fgets(line, sizeof(line), file)) {
        char login[NICK_LEN], password[MSG_LEN];
        if (sscanf(line, "%127[^:]:%1023s", login, password) == 2) {
            if (!login_already_exists(*banned_clients, login)) {
                *logged_in_clients = add_logged_in_client(*logged_in_clients, login, password);
            }
        }
    }
}

void display_clients(Client *liste) {
    Client *curr = liste;
    while (curr) {
        printf("Client FD=%d, IP=%s, Port=%d , Nickname=%s , Login=%s\n",curr->fd,curr->ip, curr->port, curr->nick_sender, curr->login);
        curr = curr->next;
    }
}

void free_clients(Client *liste) {
    Client *curr = liste;
    while (curr) {
        Client *next = curr->next;
        close(curr->fd);
        free(curr);
        curr = next;
    }
}

void free_logged_in_clients(Logged_in_clients *liste) {
    Logged_in_clients *curr = liste;
    while (curr) {
        Logged_in_clients *next = curr->next;
        free(curr);
        curr = next;
    }
}

