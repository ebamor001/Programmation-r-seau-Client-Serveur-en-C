#include "common.h"        // MSG_LEN, read_all, write_all
#include "msg_struct.h"    // for the structe message
#include "client_list.h" // for the chained list of clients
#include "server_commands.h"
#include "file_exchange_commands.h"

#include <string.h>
#include <stdbool.h>
#include <dirent.h>

void send_server_error(int sockfd, struct message *msgstruct, const char *msg) {
    msgstruct->pld_len = 0;
    // keep the type and nickname as is
    strncpy(msgstruct->infos, msg, INFOS_LEN - 1);
    msgstruct->infos[INFOS_LEN - 1] = '\0';
    if (msgstruct->type==NICKNAME_NEW) {
        msgstruct->nick_sender[0] = '\0'; //let nick_sender empty to indicate the nickname change was not accepted
    } 
    msgstruct->type = UNICAST_SEND; // so that the client knows it's a simple message and not a ban or other special command
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
}

//0 if everything is fine, -1 if the client closed the connection, 1 if an error message was sent
int handle_no_login(int sockfd, Client **client_list, struct message *msgstruct, int * closed) {
    if (client_has_login(*client_list, sockfd)==1) {
        return 0; 
    }
    if (msgstruct->type == LOGIN_REQUEST) {
        // the client is already trying to set a login, no need to send an error message
        return 0;
    }
    if (msgstruct->pld_len > 0) {
        char buffer[msgstruct->pld_len];
        //in order to clear the payload from the socket and avoid messing up the next message
        read_all(sockfd, buffer, msgstruct->pld_len, closed);
        if (*closed) return -1; // the client closed the connection
    }
    //beside of newlogin request, the client can't send any other request if it has no login yet
    char buff[MSG_LEN];
    sprintf(buff, "[Server] : You must choose a login first with /login <your login> <your password>\n");
    prepare_msgstruct(msgstruct, LOGIN_REQUEST, "", buff, 0);
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    return 1; 
}

void login_ok(int sockfd, struct message *msgstruct, Client **client_list) {
    // update the client list to set the login and the nickname as the client's nickname
    set_login(*client_list, sockfd, msgstruct->infos); 
    redefine_nickname(*client_list, sockfd, msgstruct->infos);
    char nick_sender[NICK_LEN];
    strncpy(nick_sender, msgstruct->infos, NICK_LEN ); //let nick_sender containing the login as default nickname
    prepare_msgstruct(msgstruct, LOGIN_OK, nick_sender, "", 0);
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    send_user_history(sockfd,nick_sender); // send the user history after login
}
void login_fail(int sockfd, struct message *msgstruct) {
    const char * reason = "[Server] : Login failed, wrong password. Please try again with /login <your login> <your password>\n"; 
    prepare_msgstruct(msgstruct, LOGIN_FAIL, "", reason, 0);
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
}
void handle_login_request(int sockfd, Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, Client **client_list, struct message *msgstruct, FILE * file) {
    char password[MSG_LEN];
    int closed = 0;
    read_all(sockfd, password, msgstruct->pld_len, &closed);
    if (closed) {
        return; 
    }
    password[msgstruct->pld_len] = '\0'; // null-terminate the password string
    if (login_already_exists(*banned_clients, msgstruct->infos)) {
        // the login exists but is banned
        char buff[MSG_LEN];
        sprintf(buff, "[Server] : This login %s is banned. Sorry, you cannot log in with it :) .\n", msgstruct->infos);
        send_server_error(sockfd, msgstruct, buff);
        return;
    } else if (login_already_exists(*logged_in_clients, msgstruct->infos)) {
        if (verify_password(*logged_in_clients, msgstruct->infos, password) ) {
            login_ok(sockfd, msgstruct, client_list);
        } else {
            login_fail(sockfd, msgstruct);
        }
    }else {
        // new login, add to the logged_in_clients list
        *logged_in_clients = add_logged_in_client(*logged_in_clients, msgstruct->infos, password);
        //append the new login to the users.db file
        fprintf(file, "%s:%s\n", msgstruct->infos, password);
        fflush(file); // ensure it's written to disk immediately
        login_ok(sockfd, msgstruct, client_list);
    }
}

void handle_newnick_request(int sockfd, Client **client_list, struct message *msgstruct) {
    char buff[MSG_LEN];
    if (nickname_exists(*client_list, msgstruct->infos)) {
        // Nickname déjà pris
        sprintf(buff, "[Server] : nickname %s already taken, please choose another one with /nick <your pseudo>\n", msgstruct->infos);
        send_server_error(sockfd, msgstruct, buff);
        return;
    } else {
        // Nickname accepted, save the client nickname in the client list
        redefine_nickname(*client_list, sockfd, msgstruct->infos);
#ifdef DEBUG
        printf("Updated client list:\n");
        display_clients(*client_list);
#endif
        sprintf(buff, "[Serveur] : Welcome on the chat %s !\n", msgstruct->infos);
        char nick_sender[NICK_LEN];
        strncpy(nick_sender, msgstruct->infos, NICK_LEN ); 
        prepare_msgstruct(msgstruct, NICKNAME_NEW, nick_sender, buff, 0);
        write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    }
}

void handle_whois_request(int sockfd, Client *client_list, struct message *msgstruct) {

    printf("Sending the infos of %s to client %s\n",msgstruct->infos, msgstruct->nick_sender);
    char buff[MSG_LEN];
    Client *curr = client_list;
    if (nickname_exists(client_list, msgstruct->infos) == 0) {
        sprintf(buff, "[server] no user found with nickname %s\n",msgstruct->infos);
    }
    else {
        while (curr != NULL) {
            if (strcmp(curr->nick_sender, msgstruct->infos) == 0) {
                sprintf(buff, "[Server] : %s connected since %s with IP address %s and port number %d\n",
                        msgstruct->infos, ctime(&curr->connect_time), curr->ip, curr->port);
                break;
            }
            curr = curr->next;
        }
    }
    //send back the list of nicknames
    prepare_msgstruct(msgstruct, NICKNAME_INFOS, "server", buff, 0);
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
}

void handle_who_request(int sockfd, Client *client_list, struct message *msgstruct) {
    char list_nicknames[INFOS_LEN] = "[Server] : Online users are :\n";
    Client *curr = client_list;

    while (curr != NULL) {
        if (curr->nick_sender[0] != '\0') {
            strcat(list_nicknames, "- ");
            strcat(list_nicknames, curr->nick_sender);
            strcat(list_nicknames, "\n");
        }
        curr = curr->next;
    }
    //more adequate to  send back the list of nicknames in a separate payload cause it can become long fast
    prepare_msgstruct(msgstruct, NICKNAME_LIST, "server", NULL, strlen(list_nicknames));
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    write_all(sockfd, list_nicknames, msgstruct->pld_len);
    printf("Sending back the list of nicknames to client %s\n", msgstruct->nick_sender);
}

void handle_msgall_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed) {
    char buff[MSG_LEN];
    read_all(sockfd, buff, msgstruct->pld_len, closed); // read the actual message
    if (*closed) return;
    buff[msgstruct->pld_len] = '\0';
    // broadcast to all other clients
    Client *curr = client_list;
    char tmp[MSG_LEN+NICK_LEN+4]; // extra space for formatting
    snprintf(tmp, sizeof(tmp), "[%s] : %s", msgstruct->nick_sender, buff);
    while (curr != NULL) {
        if (curr->nick_sender[0] != '\0' && curr->fd != sockfd) { // only send to clients with a nickname and not to the sender 
            char nick_sender[NICK_LEN];
            strncpy(nick_sender, msgstruct->nick_sender, NICK_LEN );
            prepare_msgstruct(msgstruct, BROADCAST_SEND, nick_sender, NULL, strlen(tmp));
            write_all(curr->fd, (char*)msgstruct, sizeof(*msgstruct));
            write_all(curr->fd, tmp, msgstruct->pld_len);
        }
        curr = curr->next;
    }
    Client *sender = find_client(client_list, sockfd);
    save_to_history(sender->login,"all",buff,true,true);
    for (Client *c = client_list; c != NULL; c = c->next) {
        if (c->nick_sender[0] != '\0' && c->fd != sockfd) { // only save for clients with a nickname and not the sender
            save_to_history(c->nick_sender, sender->login, buff, true, false);
        }
    }
    printf("Broadcast message from %s sent to all other clients\n", msgstruct->nick_sender);
}
void handle_msg_request(int sockfd, Client *client_list, struct message *msgstruct, int *closed) {
    char buff[MSG_LEN];
    read_all(sockfd, buff, msgstruct->pld_len, closed); // read the actual message
    if (*closed) return; 
    buff[msgstruct->pld_len] = '\0';
     
    if (nickname_exists(client_list, msgstruct->infos) == 0) {
        // client does not exist
        sprintf(buff, "[server] no user found with nickname %s\n",msgstruct->infos);
        send_server_error(sockfd, msgstruct, buff);
        return;
    }
    Client* sender = find_client(client_list, sockfd);
    int receiver_fd = find_client_by_nick(client_list, msgstruct->infos);
    Client *receiver = find_client(client_list, receiver_fd);  

    save_to_history(sender->login, receiver->login, buff, false, true);
    save_to_history(receiver->login, sender->login, buff, false, false);// save in the history of the sender and the receiver
    char tmp[MSG_LEN + NICK_LEN + 4];
    snprintf(tmp, sizeof(tmp), "[%s] : %s", sender->login, buff);

    Client *curr = client_list;
    while (curr != NULL) {
        if (strcmp(curr->nick_sender, msgstruct->infos) == 0) {
            //no need to change msgstruct->nick_sender and type
            msgstruct->pld_len = strlen(tmp);
            msgstruct->infos[0] = '\0';
            write_all(curr->fd, (char*)msgstruct, sizeof(*msgstruct));
            write_all(curr->fd, tmp, msgstruct->pld_len);
            break;
        }
        curr = curr->next;
    }
}

void handle_echo_request(int sockfd, struct message *msgstruct, int * quit , int * closed) {
    char buff[MSG_LEN];
    read_all(sockfd, buff, msgstruct->pld_len, closed);
    if (*closed) return;
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
    write_all(sockfd, buff, msgstruct->pld_len);
}


void handle_ban_request(int sockfd, Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, Client **client_list, struct message *msgstruct, FILE * file_banned) {
    //check if the requester is admin
    char buff[MSG_LEN];
    Client *admin_client = find_client(*client_list, sockfd);
    
    if (strcmp(admin_client->login, "admin") != 0) {
        sprintf(buff, "[Server] : You don't have the rights to ban a user\n");
        send_server_error(sockfd, msgstruct, buff);
        return;
    }
    //we can ban someone even if he is not connected but his login must exist in the database of logins
    if (nickname_logged_in(*logged_in_clients, msgstruct->infos) == 0) {
        sprintf(buff, "[Server] : No user found with login %s\n", msgstruct->infos);
        send_server_error(sockfd, msgstruct, buff);
        return;
    }
    char return_msg[MSG_LEN];
    // Check if the user with this login is currently connected
    Client *curr = *client_list;
    while (curr != NULL) {
        if (strcmp(curr->login, msgstruct->infos) == 0) {
            // send a message to the banned user before closing the connection
            char ban_msg[MSG_LEN];
             struct message ban_msgstruct;
            memset(&ban_msgstruct, 0, sizeof(ban_msgstruct));
            sprintf(ban_msg, "[Server] : You have been banned by the admin. Connection closing...\n");
            prepare_msgstruct(&ban_msgstruct, BAN_USER, "admin", ban_msg, 0);
            write_all(curr->fd, (char*)&ban_msgstruct, sizeof(ban_msgstruct));

            // confirmation for admin (we’ll send it later)
            sprintf(return_msg, "[Server] : User %s has been successfully banned and will be disconnected\n", msgstruct->infos);
            break;
        }
        curr = curr->next;
    }
    if (curr == NULL) {
        // user is not currently connected
        sprintf(return_msg, "[Server] : User %s is not currently connected but will be banned \n", msgstruct->infos);
    }
    //whether the user is  connected  or not we should ban him by adding his login to the banned list et ainsi to the banned file
    Logged_in_clients *acc = *logged_in_clients;
    while (acc != NULL) {
        if (strcmp(acc->login, msgstruct->infos) == 0) {
            // write in the banned file
            fprintf(file_banned, "%s:%s\n", acc->login, acc->password);
            fflush(file_banned);
            printf("[DEBUG] banned %s written to banned_users.db\n", acc->login);


            // add to the banned list
            *banned_clients = add_logged_in_client(*banned_clients, acc->login, acc->password);
            break;
        }
        acc = acc->next;
    }
    
    //send a confirmation message to the admin (use another structure to avoid that the infos of the banned user appears in the admin's infos field)
    struct message confirm_msg;
    memset(&confirm_msg, 0, sizeof(confirm_msg));
    prepare_msgstruct(&confirm_msg, UNICAST_SEND, "server", return_msg, 0);
    write_all(sockfd, (char*)&confirm_msg, sizeof(confirm_msg)); 
}

void handle_quit_request(int sockfd, Client **client_list, struct message *msgstruct) {
    msgstruct->type = QUIT;
    msgstruct->pld_len = 0;
    strncpy(msgstruct->nick_sender, "server", NICK_LEN - 1);
    msgstruct->nick_sender[NICK_LEN - 1] = '\0';
    write_all(sockfd, (char*)msgstruct, sizeof(*msgstruct));
}

