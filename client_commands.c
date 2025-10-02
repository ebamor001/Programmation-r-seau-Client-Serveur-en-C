#include "client_commands.h"
#include <stdio.h>
#include <string.h>
#include "common.h" //for MSG_LEN


int validity_of_nickname(const char *nickname) {
	if (nickname == NULL || strlen(nickname) == 0 || strlen(nickname) >= NICK_LEN) {
		return 0; // Invalid 
	}
	// Check for spaces or special characters in the nickname
	for (size_t i = 0; i < strlen(nickname); i++) {
		char c = nickname[i];
		if (!((c >= '0' && c <= '9') ||(c >= 'A' && c <= 'Z') ||(c >= 'a' && c <= 'z'))) {
            return 0; // invalid
        }
	}
	return 1; // Valid 
}



// Returns -1 if error or nthg to do, 0 if we're gonna send just a structure later , 1 if there is a playload to send after
int handle_client_command(const char *input, struct message *msgstruct, char *current_nickname, char * message_to_send) {
    if (strncmp(input, "/quit", 5) == 0) {
        prepare_msgstruct(msgstruct, QUIT, current_nickname, NULL, 0);
        return 0; 
    }
    else if (strncmp(input, "/login", 6) == 0) {
        char login[NICK_LEN];
        char password[MSG_LEN];
        if (sscanf(input + 7, "%s %s", login, password) != 2) {
            printf("Usage: /login <username> <password>\n");
            return -1;
        }
        prepare_msgstruct(msgstruct, LOGIN_REQUEST, current_nickname, login, strlen(password));
        strncpy(message_to_send, password, MSG_LEN - 1);
        return 1;
    }
    else if (strncmp(input, "/nick", 5) == 0) {
        char new_nick[NICK_LEN];
        if (sscanf(input + 6, "%s", new_nick) != 1) {
            printf("Usage: /nick <pseudo>\n");
            return -1;
        }
        if (!validity_of_nickname(new_nick)) {
            printf("Invalid nickname! It must contain only alphanumeric characters and have less than %d characters.\n", NICK_LEN - 1);
            return -1;
        }
        prepare_msgstruct(msgstruct, NICKNAME_NEW, current_nickname, new_nick, 0);
        return 0;
    }
    else if (strncmp(input, "/whois", 6) == 0) {
        char nick_who[NICK_LEN];
        if (sscanf(input + 7, "%s", nick_who) != 1) {
            printf("Usage: /whois <nickname>\n");
            return -1;
        }
        //no need to ask for invalid nicknames to the server
        if (!validity_of_nickname(nick_who)) {
            printf("Invalid nickname! It must contain only alphanumeric characters and have less than %d characters.\n", NICK_LEN - 1);
            return -1;
        }
        prepare_msgstruct(msgstruct, NICKNAME_INFOS, current_nickname, nick_who, 0);
        return 0;
    }
    else if (strncmp(input, "/who", 4) == 0) {
        prepare_msgstruct(msgstruct, NICKNAME_LIST, current_nickname, NULL, 0);
        return 0;
    }
    else if (strncmp(input, "/msgall", 7) == 0) {
        if (sscanf(input + 8, "%[^\n]", message_to_send) != 1) {
            printf("Usage: /msgall <message>\n");
            return -1;
        }
        prepare_msgstruct(msgstruct, BROADCAST_SEND, current_nickname, NULL, strlen(message_to_send));
        return 1; 
    }
    else if (strncmp(input, "/msg", 4) == 0) {
        char dest[NICK_LEN];
        if (sscanf(input + 5, "%s %[^\n]", dest, message_to_send) != 2) {
            printf("Usage: /msg <pseudo> <message>\n");
            return -1;
        }
        if (!validity_of_nickname(dest)) {
            printf("Invalid nickname! It must contain only alphanumeric characters and have less than %d characters.\n", NICK_LEN - 1);
            return -1;
        }
        prepare_msgstruct(msgstruct, UNICAST_SEND, current_nickname, dest, strlen(message_to_send));
        return 1;
    }
    else if (strncmp(input, "/ban", 4) == 0) {
        char dest[NICK_LEN];
        if (sscanf(input + 5, "%s", dest) != 1) {
            printf("Usage: /ban <pseudo>\n");
            return -1;
        }
        if (!validity_of_nickname(dest)) {
            printf("Invalid nickname! It must contain only alphanumeric characters and have less than %d characters.\n", NICK_LEN - 1);
            return -1;
        }
        prepare_msgstruct(msgstruct, BAN_USER, current_nickname, dest, 0);
        return 0; 
    }
    else if (strncmp(input, "/sendfile ", 10)==0){
        char file_path[512];
        if (sscanf(input + 10, "%s", file_path) != 1) {
            printf("Usage: /sendfile <path/to/file>\n");
            return -1;
        }
        FILE* f=fopen(file_path,"rb"); 
        if(f==NULL){
            perror("fopen");
            return -1;
        }
        fseek(f, 0, SEEK_END);
        long file_size= ftell(f);
        fseek(f, 0, SEEK_SET);
        //find the file name from the path
        char *filename = strrchr(file_path, '/'); // find last occurrence of '/' and return pointer to it
        if (filename) filename++; // move past the '/'
        else filename = file_path; // no '/' found, the whole path is the filename

        //the structure to inform the server we want to send a file
        prepare_msgstruct(msgstruct, FILE_UPLOAD, current_nickname, filename, file_size);

        fclose(f);

        //we store the file path in message_to_send to be able to open it again in client.c and read its content to send it to the server
        strncpy(message_to_send, file_path, MSG_LEN - 1);

        return 2; 
    }else if (strncmp(input, "/listfiles", 10) == 0) {
        prepare_msgstruct(msgstruct, FILE_LIST, current_nickname, NULL, 0);
        return 0; 
    }else if (strncmp(input, "/getfile ", 9) == 0) {
        char filename[256];
        if (sscanf(input + 9, "%s", filename) != 1) {
            printf("Usage: /getfile <filename>\n");
            return -1;
        }
        prepare_msgstruct(msgstruct, FILE_DOWNLOAD, current_nickname, filename, 0);
        return 0; 
    }else if (strncmp(input, "/send", 5) == 0) {
        char username[NICK_LEN];
        char filename[256];
        if (sscanf(input + 6, "%s %s",  username, filename) != 2) {
            printf("Usage: /send <username> <filename>\n");
            return -1;
        }
        prepare_msgstruct(msgstruct, FILE_REQUEST, current_nickname, username, strlen(filename));
        strncpy(message_to_send, filename, MSG_LEN - 1);
        message_to_send[MSG_LEN - 1] = '\0';
        return 1;   
    }
    else {
        // default: echo
        strncpy(message_to_send, input, MSG_LEN - 1);
        prepare_msgstruct(msgstruct, ECHO_SEND, current_nickname, NULL, strlen(message_to_send));
        return 1; 
    }
}

int handle_server_response(int sockfd, char *current_nickname) {
    struct message msgstruct;
    char buff[MSG_LEN];
    int closed = 0;
    // Receiving structure
    read_all(sockfd, (char*)&msgstruct, sizeof(struct message), &closed);
    if (closed) {
        printf("Server closed the connection\n");
        return -1; 
    }
    if (msgstruct.type ==LOGIN_OK) {
        //nickname initiated as login 
        strncpy(current_nickname, msgstruct.nick_sender, NICK_LEN - 1);
        current_nickname[NICK_LEN-1] = '\0';
        
        printf("Login successful! Your nickname is now defined as default:  %s , if you prefer to change it use /nick <new_nickname>\n", current_nickname);
        return 0; 
    }
    //check if the server accepted the nickname change
    else if (msgstruct.type == NICKNAME_NEW) {
        strncpy(current_nickname, msgstruct.nick_sender, NICK_LEN - 1);
        current_nickname[NICK_LEN-1] = '\0';
        printf("Nickname successfully changed to %s\n", current_nickname);
        printf("%s", msgstruct.infos);
        //no need to verify if the request was accepted cause if not the server sends an error message with UNICAST_SEND type and empty nick_sender
        return 0; 
    }
    else if (msgstruct.type == BAN_USER) {
        printf("%s", msgstruct.infos);
        close(sockfd);
        return -1; // signal the caller to close the connection and quit
    }
    else if (msgstruct.type == QUIT) {
        printf("Server acknowledged quit request. Closing connection.\n");
        close(sockfd);
        return -1; 
    }
    else if ( (msgstruct.type == UNICAST_SEND && msgstruct.pld_len == 0 ) || msgstruct.type == NICKNAME_INFOS 
    || msgstruct.type == LOGIN_FAIL || msgstruct.type == LOGIN_REQUEST || msgstruct.type == FILE_ACK)  {
        printf("%s", msgstruct.infos);
        return 0; 
    }
    else if (msgstruct.type == FILE_DOWNLOAD){
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "./%s", msgstruct.infos);
        msgstruct.infos[INFOS_LEN - 1] = '\0';

        // receive the file in chunks and save it
        int ret =recv_file_chunks(sockfd, filepath, msgstruct.pld_len, &closed);
        if (closed) {
            printf("Server closed the connection while downloading file\n");
            return -1;
        }
        if (ret == -1) {
            printf("Error receiving file %s\n", filepath);
            return -1;
        }
        
        printf("[Client] File %s downloaded successfully (%d bytes)\n",
            filepath, msgstruct.pld_len);
        return 0;
    } else if (msgstruct.type== FILE_REQUEST){
        printf("%s wants you to accept to transfer of the file named \"%s\". Do you accept? [Y/N]", msgstruct.nick_sender, msgstruct.infos);
        int c = getchar();
        while (c != 'Y' && c != 'y' && c != 'N' && c != 'n' && c != EOF) {
            printf("Please respond with Y or N: \n");
            c = getchar(); //EOF if the user closed the terminal
        }
        struct message response;
        if (c == 'N' || c == 'n' || c == EOF) {
            response.type = FILE_REJECT;
            response.pld_len = strlen(msgstruct.infos); // the filename length
            strncpy(response.nick_sender, current_nickname, NICK_LEN - 1);
            strncpy(response.infos, msgstruct.nick_sender, INFOS_LEN - 1);
            write_all(sockfd, (char*)&response, sizeof(response));
            write_all(sockfd, msgstruct.infos, response.pld_len); // send the filename as payload
            return 0;
        }else {
            response.type = FILE_ACCEPT;
            //create a listening socket to receive the file
            int listenfd = handle_bind("0"); // bind to any available port
            if (listenfd == -1) {
                printf("Error setting up listening socket for file transfer.\n");
                return -1;
            }
            int ret = listen(listenfd, 1);
            die(ret, "listen");

            //get the port number
            struct sockaddr_in6 addr;
            socklen_t len = sizeof(addr);
            getsockname(listenfd, (struct sockaddr*)&addr, &len);
            int port = ntohs(addr.sin6_port);
            
            // send file_accept with payload "port: filename" to the server to forward it to the sender after adding the ip adress
            response.type = FILE_ACCEPT;
            strncpy(response.nick_sender, current_nickname, NICK_LEN - 1);
            strncpy(response.infos, msgstruct.nick_sender, INFOS_LEN - 1);
            char info[INFOS_LEN];
            snprintf(info, sizeof(info), "%d:%.100s", port, msgstruct.infos);// "port:filename"  , max 100 chars for filename to leave space for port and :
            response.pld_len = strlen(info);
            write_all(sockfd, (char*)&response, sizeof(response));
            write_all(sockfd, info, response.pld_len);

            printf("Waiting for sender to connect on port %d ...\n", port);

            // wait for the sender to connect
            struct sockaddr_storage cli;
            socklen_t cli_len = sizeof(cli);
            int connfd = accept(listenfd, (struct sockaddr*)&cli, &cli_len);
            printf("Sender connected, receiving file...\n");

            // receive the FILE_SEND structure and the file in chunks and save it
            struct message file_msg;
            memset(&file_msg, 0, sizeof(file_msg));
            int closed = 0;
            read_all(connfd, (char*)&file_msg, sizeof(file_msg), &closed);
            if (closed) {
                printf("Connection closed while waiting for file data.\n");
                close(connfd);
                close(listenfd);
                return -1;
            }
            if (file_msg.type == FILE_SEND) {
                char filepath[512];
                snprintf(filepath, sizeof(filepath), ".resa1/inbox/%s", file_msg.infos);
                int ret = recv_file_chunks(connfd, filepath, file_msg.pld_len, &closed);
                if (ret == -1 || closed) {
                    printf("Error receiving file %s\n", filepath);
                    close(connfd);
                    close(listenfd);
                    return -1;
                }
                printf("File %s received successfully (%d bytes)\n", filepath, file_msg.pld_len);
            } else if (file_msg.type == FILE_REJECT) {
                printf("Sender had issues with opening the file.\n");
                close(connfd);
                close(listenfd);
                return 0;
            } 
            
            // send FILE_ACK to the sender
            struct message ack;
            memset(&ack, 0, sizeof(ack));
            ack.type = FILE_ACK;
            strncpy(ack.nick_sender, current_nickname, NICK_LEN - 1);
            strncpy(ack.infos, msgstruct.infos, INFOS_LEN - 1);
            ack.pld_len = 0;
            write_all(connfd, (char*)&ack, sizeof(ack));

            close(connfd);
            close(listenfd);
        }
        
    } else if (msgstruct.type == FILE_ACCEPT){  
        int port;
        char filepath[256], ipstr[INET6_ADDRSTRLEN];
        if (sscanf(msgstruct.infos, "[%[^]]]:%d:%s", ipstr, &port, filepath) != 3) {
            printf("msgstruct.infos = %s\n", msgstruct.infos);
            printf("Invalid FILE_ACCEPT info format.\n");
            return -1;
        }
        //extract the filename from the path
        char *filename = strrchr(filepath, '/'); // find last occurrence of '/' and return pointer to it
        if (filename) filename++; // move past the '/'
        else filename = filepath; // no '/' found, the whole path is the filename

        printf("%s accepted your file transfer request for the file named \"%s\"\n", msgstruct.nick_sender, filename);        

        //connect to the receiver;
        char port_str[6];
        snprintf(port_str, sizeof(port_str), "%d", port);
        int connfd = handle_connect(ipstr, port_str);
        if (connfd == -1) {
            printf("Error connecting to receiver for file transfer.\n");
            return -1;
        }

        //send the file in chunks
        struct message send_struct;
        memset(&send_struct, 0, sizeof(send_struct));
        send_struct.type = FILE_SEND;
        FILE *f = fopen(filepath, "rb");
        if (!f) {
            printf("Error opening file %s for reading.\n", filepath);
            struct message err_msg;
            prepare_msgstruct(&err_msg, FILE_REJECT, current_nickname, filename, 0);
            write_all(connfd, (char*)&err_msg, sizeof(err_msg));
            close(connfd);
            return 0;// no need to close everything if we can't open the file , we just inform the client and quit
        }
        fseek(f, 0, SEEK_END);
        long filesize = ftell(f);
        fseek(f, 0, SEEK_SET);
        send_struct.pld_len = filesize;
        strncpy(send_struct.nick_sender, current_nickname, NICK_LEN - 1);
        strncpy(send_struct.infos, filename, INFOS_LEN - 1);
        write_all(connfd, (char*)&send_struct, sizeof(send_struct));
        
        char buffer[CHUNK_SIZE];
        size_t n;
        while ((n = fread(buffer, 1, CHUNK_SIZE, f)) > 0) {
            write_all(connfd, buffer, n);
        }
        fclose(f);

        // wait for FILE_ACK
        struct message ack;
        read_all(connfd, (char*)&ack, sizeof(ack), &closed);
        if (closed) {
            printf("Connection closed while waiting for FILE_ACK\n");
            close(connfd);
            return -1;
        }
        if (ack.type == FILE_ACK) {
            printf("File %s sent successfully and acknowledged by %s\n", filename, msgstruct.nick_sender);
            close(connfd);
            return 0;
        }
        
    }else if (msgstruct.type == FILE_REJECT){
        printf("%s declined your file transfer request for the file named \"%s\".\n", msgstruct.nick_sender, msgstruct.infos);
        return 0;
    }
  
    // Receiving payload if any (for echo_request ,nickname_list, broadcast , unicast and HISTORY_SEND)
    read_all(sockfd, buff, msgstruct.pld_len, &closed); //for echo_request ,nickname_list, boradcast and unicast (if no error : if the person does exists)
    
    
    if (closed) {
        printf("Server closed the connection\n");
        return -1;
    }
    buff[msgstruct.pld_len] = '\0';

    /*printf("Structure received : pld_len=%d / nick_sender=%s / type=%s / infos=%s\n",
           msgstruct.pld_len, msgstruct.nick_sender,
           msg_type_str[msgstruct.type], msgstruct.infos);*/
    printf("Message received: %s\n", buff);

    return 0;
}

