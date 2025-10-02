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
#include "msg_struct.h"
#include "client_commands.h"


void echo_client(int sockfd,  char * current_nickname) {
	struct message msgstruct;
	char buff[MSG_LEN];
	int n;
	// Setting up the poll structure
	struct pollfd sock_array[2];
	sock_array[0].fd=STDIN_FILENO; 
	sock_array[0].events=POLLIN;	
	sock_array[0].revents=0;
	sock_array[1].fd=sockfd;
	sock_array[1].events=POLLIN;
	sock_array[1].revents=0;
	while (1) {	
		// Cleaning memory
		memset(&msgstruct, 0, sizeof(struct message)); //all fields to \0
		memset(buff, 0, MSG_LEN);
		int ret=poll(sock_array,2,-1);
		if (ret==-1){
			perror("poll");
			close(sockfd);
			exit(EXIT_FAILURE);
		}
		//check if data is available on either stdin or the socket
		if ((sock_array[0].revents & POLLIN)==POLLIN)
		{
			// Getting message from client
			n = 0;
			while ((buff[n++] = getchar()) != '\n' && n < MSG_LEN) {} // trailing '\n' will be sent
			if (n == MSG_LEN && buff[n - 1] != '\n') {
				fprintf(stderr, "Message ignored: too long to send\n");
				int c;
        		while ((c = getchar()) != '\n' && c != EOF) {} ; // clear the rest of the line so that it doesn't interfere with next input
			}
			else {
				char message_to_send[MSG_LEN];
				// Filling structure
				int res = handle_client_command(buff, &msgstruct, current_nickname, message_to_send);
				if (res == -1) {
					continue;// error in command or we did what we needed to do, ignore and wait for next input
				}
				else if (res >= 0) {
					// Sending structure
					write_all(sockfd, (char*)&msgstruct, sizeof(msgstruct));
					// Sending payload if any
					if (res == 1) {
						write_all(sockfd, message_to_send, msgstruct.pld_len);
					}
					//if its a senfile command we need to read the file and send its content
					else if (res == 2) {
						FILE* f = fopen(message_to_send, "rb");
						if (!f) { perror("fopen"); continue; }
						char buffer[CHUNK_SIZE];
						size_t n;
						while ((n = fread(buffer, 1, CHUNK_SIZE, f)) > 0) {
							write_all(sockfd, buffer, n);
						}
						fclose(f);
						printf("[Client] File sent successfully!\n");
					}
				}
				// Cleaning memory
				memset(&msgstruct, 0, sizeof(struct message));
				memset(buff, 0, MSG_LEN);
			}
		}
		if ((sock_array[1].revents & POLLIN)==POLLIN){
			if (handle_server_response(sockfd, current_nickname) == -1) {
        		break;
   			}
		}
		if ((sock_array[1].revents & POLLHUP) == POLLHUP) {
			printf("Server closed the connection\n");
			int ret= close(sockfd);
			die(ret,"close");
			break;
		}
		//resetting revents
		sock_array[0].revents=0;
		sock_array[1].revents=0;
	}
}


int main(int argc, char *argv[]) {
	//checking arguments
	if (argc != 3) {
		fprintf(stderr, "Usage: %s <server_address> <server_port>\n", argv[0]);
		exit(EXIT_FAILURE);
	}
	const char *SERV_ADDR = argv[1];
	const char *SERV_PORT = argv[2];

	int sfd;
	sfd = handle_connect(SERV_ADDR, SERV_PORT);
	printf("Connecting to server ... done!\n");
	char current_nickname[NICK_LEN]="\0"; // no nickname yet
	echo_client(sfd, current_nickname);
	close(sfd);
	return EXIT_SUCCESS;
}

