#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <poll.h>

#include "common.h"
#include "client_list.h"
#include "msg_struct.h"
#include "server_commands.h"
#include "file_exchange_commands.h"

void accept_new_client(int listen_fd, struct pollfd *sock_array,  Client **client_list, int *client_count) {
    struct sockaddr_storage cli;
    socklen_t len = sizeof(cli);
    int connfd = accept(listen_fd, (struct sockaddr*)&cli, &len);
    die(connfd, "accept");

	char ipstr[INET6_ADDRSTRLEN];
    int port;
	if (cli.ss_family == AF_INET) {
        struct sockaddr_in *s = (struct sockaddr_in*)&cli;
        inet_ntop(AF_INET, &s->sin_addr, ipstr, sizeof ipstr); // convert the IP (binary) to a string ; is equivalent to inet_ntoa but works for IPv6 too
        port = ntohs(s->sin_port);
    } else if (cli.ss_family == AF_INET6) { 
        struct sockaddr_in6 *s = (struct sockaddr_in6*)&cli;
		if (IN6_IS_ADDR_V4MAPPED(&s->sin6_addr)) {
			//it's an IPv4-mapped IPv6 address
			//convert it to a regular IPv4 address
			struct in_addr ipv4addr;
			memcpy(&ipv4addr, &s->sin6_addr.s6_addr[12], sizeof(ipv4addr));
			inet_ntop(AF_INET, &ipv4addr, ipstr, sizeof ipstr);
		} else {
			// IPv6 normale
			inet_ntop(AF_INET6, &s->sin6_addr, ipstr, sizeof ipstr);
		}
        port = ntohs(s->sin6_port);
    }

    if (*client_count >= MAX_CLIENTS-1) { // -1 for the listening socket
        printf("Max clients reached. Connection %d rejected.\n", connfd);
        int ret = close(connfd);
        die(ret,"close");   
        return;
    }
    (*client_count)++;
    for (int j = 1; j < MAX_CLIENTS; j++) {
        if (sock_array[j].fd == -1) {
            sock_array[j].fd = connfd;
            sock_array[j].events = POLLIN;
            break;
        }
    }
    *client_list = add_client(*client_list, connfd, ipstr, port, "anonymous");
    printf("New client connected, fd=%d\n", connfd);

	// send the "please login with /login" msg
    struct message msg;
    memset(&msg, 0, sizeof(msg));
	msg.type = UNICAST_SEND;
	msg.nick_sender[0] = '\0'; // no nickname yet
	msg.pld_len = 0;
	strncpy(msg.infos, "[Server] : Please login with /login <your login> <your password>\n", INFOS_LEN - 1);
	msg.infos[INFOS_LEN - 1] = '\0';
	write_all(connfd, (char*)&msg, sizeof(msg));
	
    #ifdef DEBUG
    printf("Current client list:\n");
    display_clients(*client_list);
    #endif
}

void echo_server(int sockfd, Logged_in_clients** logged_in_clients, Logged_in_clients** banned_clients, Client* client_list, int* closed, int* quit, FILE * file, FILE * file_banned) {
	*quit=0;
	*closed=0;
	struct message msgstruct;
	//1-receiving structure
	read_all(sockfd, (char*)&msgstruct, sizeof(struct message),closed);
	if (*closed==1) return;
	printf("structure received :pld_len: %i / nick_sender: %s / type: %s / infos: %s\n", msgstruct.pld_len, msgstruct.nick_sender, msg_type_str[msgstruct.type], msgstruct.infos);
	//2- check if the client has a nickname if not send an error message and return
	if (handle_no_login(sockfd, &client_list, &msgstruct, closed) != 0) {
		return; // either the client closed the connection or an error message was sent cause not logged in yet
	}
	//3-handle the request
	switch (msgstruct.type) {
		case LOGIN_REQUEST:
			handle_login_request(sockfd, logged_in_clients,banned_clients, &client_list, &msgstruct, file);
			break;
		case NICKNAME_NEW:
			handle_newnick_request(sockfd, &client_list, &msgstruct);
			break;
		case NICKNAME_LIST:
			handle_who_request(sockfd, client_list, &msgstruct);
			break;
		case NICKNAME_INFOS:
			handle_whois_request(sockfd, client_list, &msgstruct);
			break;
		case ECHO_SEND:
			handle_echo_request(sockfd, &msgstruct, quit, closed);
			break;
		case UNICAST_SEND:
			handle_msg_request(sockfd, client_list, &msgstruct, closed);
			break;
		case BROADCAST_SEND:
			handle_msgall_request(sockfd, client_list, &msgstruct, closed);
			break;
		case BAN_USER:
			handle_ban_request(sockfd, logged_in_clients, banned_clients, &client_list, &msgstruct, file_banned);
			break;
		case FILE_UPLOAD:
			handle_sendfile_request(sockfd, &msgstruct, closed);
			break;
		case FILE_LIST:
			handle_listfiles_request(sockfd, &msgstruct);
			break;
		case FILE_DOWNLOAD:
			handle_getfile_request(sockfd, &msgstruct, closed);
			break;
		case FILE_REQUEST:
			handle_file_request(sockfd, client_list, &msgstruct, closed, 0);
			break;
		case FILE_ACCEPT:
			handle_file_request(sockfd, client_list, &msgstruct, closed, 1);
			break;
		case FILE_REJECT:
			handle_file_request(sockfd, client_list, &msgstruct, closed, 2);
			break;
		case QUIT:
			handle_quit_request(sockfd, &client_list, &msgstruct);
			*quit=1;
			return;
		default:
			break;
	}
}


void remove_client_completely(Client **list, struct pollfd *pfd) {
    *list = delete_client(*list, pfd->fd);
    pfd->fd = -1;
    pfd->events = 0;
    pfd->revents = 0;
}

void handle_client_event(struct pollfd *pfd, Logged_in_clients **logged_in_clients, Logged_in_clients **banned_clients, Client **client_list, int *client_count, FILE *file, FILE * file_banned) {
    int closed = 0, quit = 0;
    echo_server(pfd->fd, logged_in_clients, banned_clients, *client_list, &closed, &quit, file, file_banned);
    if (closed || quit) {
        printf("Client with fd %d is closing...\n", pfd->fd);
        remove_client_completely(client_list, pfd);
        (*client_count)--;
        #ifdef DEBUG
        printf("Updated client list:\n");
        display_clients(*client_list);
        #endif
    }
}
void handle_server(int listen_fd){
	struct pollfd sock_array[MAX_CLIENTS];
	int client_count=0;
    sock_array[0].fd = listen_fd;
    sock_array[0].events = POLLIN;
    sock_array[0].revents = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        sock_array[i].fd = -1;
        sock_array[i].events = 0;
        sock_array[i].revents = 0;
    }

	//	initialize an array to store client sockets /addresses and ports
	struct Client * client_list = NULL;
	struct Logged_in_clients * logged_in_clients = NULL;
	struct Logged_in_clients * banned_clients = NULL;
	 
	//create .resa1/users.db file if it does not exist and another one for banned users
	FILE * file= fopen(".resa1/users.db", "a+"); // open for reading and appending and create if it does not exist
	FILE * file_banned = fopen(".resa1/banned_users.db", "a+"); 
	if (!file || !file_banned) {
		perror("fopen");
		exit(EXIT_FAILURE);
	}
	
	//read existing logins and passwords and store them in the logged_in_clients list
	fseek(file, 0, SEEK_SET); //since a+ was used, the file position is at the end, so go back to the beginning
	fseek(file_banned, 0, SEEK_SET);

	handle_file_banned_users_db(&banned_clients, file_banned);
	handle_file_users_db(&logged_in_clients, &banned_clients, file);

	// check if admin exists (if the file was just created it won't) and if not add it with password BANANA
	if (!login_already_exists(logged_in_clients, "admin")) {
		logged_in_clients = add_logged_in_client(logged_in_clients, "admin", "BANANA");

		// also write it in users.db
		fprintf(file, "admin:%s\n", "BANANA");
		fflush(file); //else the buffer might not be written until the file is closed
	}

	while(1){
		int ret=poll(sock_array,MAX_CLIENTS,-1);
		if (ret<0){
			perror("poll");
			break;
		}
		for (int i=0; i<MAX_CLIENTS; i++){
			if (sock_array[i].fd==listen_fd && (sock_array[i].revents & POLLIN)==POLLIN){
				accept_new_client(listen_fd, sock_array, &client_list, &client_count);
			}

			if (sock_array[i].fd!=listen_fd && (sock_array[i].revents & POLLIN)==POLLIN){
				handle_client_event(&sock_array[i], &logged_in_clients, &banned_clients, &client_list, &client_count, file, file_banned);
			}

			else if (sock_array[i].fd!=listen_fd && (sock_array[i].revents & POLLHUP) == POLLHUP) {
				printf("Client with fd %d closed the connection\n", sock_array[i].fd);

				remove_client_completely(&client_list, &sock_array[i]);
				client_count--;
			}
			sock_array[i].revents=0; 		//set revents back to 0
		}	
	}
	fclose(file_banned);
	fclose(file);
	free_logged_in_clients(banned_clients);
	free_logged_in_clients(logged_in_clients);
	free_clients(client_list);
}


int main(int argc, char **argv) {
	if (argc != 2) {
		fprintf(stderr, "Usage: %s <server_port>\n", argv[0]);
		exit(EXIT_FAILURE);
	}
	const char *SERV_PORT = argv[1];

	int listen_fd;
	listen_fd = handle_bind(SERV_PORT);

	int ret=listen(listen_fd, SOMAXCONN);
	die(ret,"listen");
	
	handle_server(listen_fd);

	ret= close(listen_fd);
	die(ret,"close");
	return EXIT_SUCCESS;
}

