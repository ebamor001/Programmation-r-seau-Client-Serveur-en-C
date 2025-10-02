#include "common.h"
#include <string.h>   // memset
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>    // struct addrinfo, getaddrinfo, freeaddrinfo, AI_PASSIVE
#include <unistd.h>   // close()

void die(ssize_t status, const char* str){
    if (status==-1){
        perror(str); 
        exit(EXIT_FAILURE);
    }
}
//Wrapped read() and write() in loops to ensure complete send/receive (atomicity issue fix)

//Read the actual message ps: buf can be a structure or a string
void read_all(int fd, char *buf, size_t size,int* closed) {
	*closed=0;
	if (size == 0) return;
	size_t bytes_read = 0;
	while (bytes_read < size) {
		ssize_t result = read(fd, (char *)buf + bytes_read, size - bytes_read);
		die(result, "read");
		if (result == 0) {
			printf("Connection closed \n");
			int ret=close(fd);
			die(ret,"close");
			*closed=1;
			break;
		}
		bytes_read += result;
	}
}



//Send the actual message
void write_all(int fd, const char *buf, size_t count) {
	if (count == 0) return;
	size_t bytes_written = 0;
	while (bytes_written < count) {
		ssize_t result = write(fd, (const char *)buf + bytes_written, count - bytes_written);
		die(result, "write");
		bytes_written += result;
	}
}


int recv_file_chunks(int sockfd, const char *filepath, long filesize, int *closed) {
    FILE *f = fopen(filepath, "wb");
    if (!f) {
        perror("fopen");
        char dummy[CHUNK_SIZE];
        long remaining = filesize;
		//read and discard the incoming file data to avoid messing up the next message
        while (remaining > 0) {
            int to_read = (remaining > CHUNK_SIZE) ? CHUNK_SIZE : remaining;
            read_all(sockfd, dummy, to_read, closed);
            if (*closed) break;
            remaining -= to_read;
        }
        return -1;
    }
    long remaining = filesize;
    while (remaining > 0) {
        char buffer[CHUNK_SIZE];
        int to_read = (remaining > CHUNK_SIZE) ? CHUNK_SIZE : remaining;
        read_all(sockfd, buffer, to_read, closed);
        if (*closed) {
            fclose(f);
            remove(filepath);
            return -1;
        }
        fwrite(buffer, 1, to_read, f);
        remaining -= to_read;
    }
    fclose(f);
    return 0;
}

void prepare_msgstruct(struct message *msgstruct, enum msg_type type, const char *nick, const char *infos, int pld_len) {
    memset(msgstruct, 0, sizeof(*msgstruct));
    msgstruct->type = type;
    msgstruct->pld_len = pld_len;
    if (nick) strncpy(msgstruct->nick_sender, nick, NICK_LEN - 1);
    msgstruct->nick_sender[NICK_LEN - 1] = '\0';
    if (infos) strncpy(msgstruct->infos, infos, INFOS_LEN - 1);
    msgstruct->infos[INFOS_LEN - 1] = '\0';
}


int handle_bind(const char *SERV_PORT) {
	struct addrinfo hints, *result, *rp;
	int listen_fd;
	memset(&hints, 0, sizeof(struct addrinfo));
	hints.ai_family = AF_INET6; //IPv4 or IPv6
	hints.ai_socktype = SOCK_STREAM; //tcp
	hints.ai_flags = AI_PASSIVE; 
	if (getaddrinfo(NULL, SERV_PORT, &hints, &result) != 0) {
		perror("getaddrinfo()");
		exit(EXIT_FAILURE);
	}
	for (rp = result; rp != NULL; rp = rp->ai_next) {
		listen_fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
		if (listen_fd == -1) {
			continue;
		}
		// allow both IPv4 and IPv6 on the same socket by setting IPV6_V6ONLY to 0 
		int no = 0;
		if (rp->ai_family == AF_INET6) {
			if (setsockopt(listen_fd, IPPROTO_IPV6, IPV6_V6ONLY,&no, sizeof(no)) < 0) {
				perror("setsockopt IPV6_V6ONLY");
				close(listen_fd);
				continue;
			}
		}

		//make adress reusable on server side
		int opt=1;
		int ret =setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt , sizeof(opt));
		die(ret, "setsockopt");

		if (bind(listen_fd, rp->ai_addr, rp->ai_addrlen) == 0) {
			break;
		}
		close(listen_fd);
	}
	if (rp == NULL) {
		fprintf(stderr, "Could not bind\n");
		exit(EXIT_FAILURE);
	}
	freeaddrinfo(result);
	return listen_fd;
}


int handle_connect(const char *SERV_ADDR, const char *SERV_PORT) {
	struct addrinfo hints, *result, *rp;
	int sfd;
	memset(&hints, 0, sizeof(struct addrinfo));
	hints.ai_family = AF_UNSPEC; // IPv4 or IPv6
	hints.ai_socktype = SOCK_STREAM; // TCP
	if (getaddrinfo( SERV_ADDR, SERV_PORT, &hints, &result) != 0) {
		perror("getaddrinfo()");
		exit(EXIT_FAILURE);
	}
	//checking each address until we successfully connect
	for (rp = result; rp != NULL; rp = rp->ai_next) {
		sfd = socket(rp->ai_family, rp->ai_socktype,rp->ai_protocol);
		if (sfd == -1) {
			continue;
		}
		if (connect(sfd, rp->ai_addr, rp->ai_addrlen) != -1) {
			break;
		}
		close(sfd);
	}
	if (rp == NULL) {
		fprintf(stderr, "OUPS! Could not connect to %s:%s\n", SERV_ADDR, SERV_PORT);
		exit(EXIT_FAILURE);
	}
	freeaddrinfo(result);
	return sfd;
}
