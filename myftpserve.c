#include "myftp.h"

int main(int argc, char const *argv[]){
	if (argv[1] != NULL){
		if ((strcmp(argv[1], "-p") == 0) && argv[2] != NULL){
			server(argv[2]);
		}
		server(DEFAULT_PORT);
	}
	server(DEFAULT_PORT);
}

void server(const char* port){
	struct sockaddr_in servAddr;
	int listenfd, connectionfd;
	int numberRead;
	
	listenfd = socket(AF_INET, SOCK_STREAM, 0);
	if (listenfd < 0) {
		perror("socket");
		exit(1);
	}

	if (setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int)) < 0){
		perror("socket");
		exit(1);
	}

	memset(&servAddr, 0, sizeof(servAddr));
	servAddr.sin_family = AF_INET;
	servAddr.sin_port = htons(atoi(port));
	servAddr.sin_addr.s_addr = htonl(INADDR_ANY);

	if (bind(listenfd, (struct sockaddr*) &servAddr, sizeof(struct sockaddr_in)) < 0){
		perror("bind");
		exit(1);
	}

	if(listen(listenfd, BACKLOG) < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		exit(1);
	}

	struct sockaddr_in clientAddr;
	int len = sizeof(struct sockaddr_in);
	while(1){
		connectionfd = accept(listenfd, (struct sockaddr*) &clientAddr, &len);

		if (connectionfd < 0){
			fprintf(stderr, "%s\n", gai_strerror(errno));
			exit(1);
		}
		
		char hostName[NI_MAXHOST];
		int hostEntry;

		hostEntry = getnameinfo((struct sockaddr*) &clientAddr,
				sizeof(clientAddr),
				hostName,
				sizeof(hostName),
				NULL,
				0,
				NI_NUMERICSERV);

		if (hostEntry != 0){
			fprintf(stderr, "Error: %s\n", gai_strerror(hostEntry));
			exit(1);
		}

		int pid = fork();
		if (pid < 0){
			fprintf(stderr, "%s\n", strerror(errno));
			exit(1);
		} else if (pid > 0) {
			close(connectionfd);
			while(waitpid(0, NULL, WNOHANG) > 0){};
			continue;
		}
		printf("Child %d: Accepted connection from %s\n", getpid(), hostName); 
		int i = 0;
		while (1){
			char buf[PATH_MAX + 2] = { 0 };
			int numRead; int x = 0;
			while (numRead = read(connectionfd, &buf[x], 1) > 0, buf[x] != '\n'){
				x++;
			}

			if (numRead == 0){
				printf("EOF Detected.\n");
				exit(0);
			}	

			if (buf[0] == 'Q'){
				handleExit(connectionfd);
			}

			if (buf[0] == 'C'){
				handleRCD(connectionfd, buf+1);
			}

			if (buf[0] == 'D'){
				int datafd = setUpDataConnectionServer(connectionfd);
				if (datafd < 0) {
					fprintf(stderr, "%s\n", "Data Connection Failed.\n");
					continue;
				}
				
				char newbuf[PATH_MAX + 2] = { 0 };
				readFromFD(connectionfd, newbuf);
				
				if (newbuf[0] == 'L'){
					writeToFD(connectionfd, "A\n");
					handleRLS(datafd);
					close(datafd);
					continue;

				} else if (newbuf[0] == 'G'){
					char message[PATH_MAX + 2] = { 0 };
					char* path = strtok(newbuf+1, "\n");

					if (isDirectory(path)){
						sprintf(message, "EPath is a directory.\n");
						writeToFD(connectionfd, message);
						continue;
					}
					int filefd = open(path, O_RDONLY);
					if (filefd < 0){
						sprintf(message, "E%s\n", strerror(errno));
						writeToFD(connectionfd, message);
						continue;
				
					} else {
						writeToFD(connectionfd, "A\n");
						handleGet(filefd, datafd, path);
						close(datafd);	
						
					}

				} else if (newbuf[0] == 'P'){
					char message[PATH_MAX + 2] = { 0 };
					char* path = strtok(newbuf+1, "\n");
					handlePut(connectionfd, datafd, path);
					close(datafd);
				} else {
					fprintf(stderr, "%s\n", "Data Connection Request Failed.\n");
					close(datafd);
					continue;
				}
			}
		}
	}
}

void handleGet(int filefd, int datafd, char* path){	
	int numRead;
	char buffer[512];
	while((numRead = read(filefd, buffer, 512)) > 0){
		write(datafd, buffer, numRead);
	}
}

void handlePut(int connectionfd, int datafd, char* path){
	char response[PATH_MAX + 2] = { 0 };
	int filefd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0644);
	if (filefd < 0){
		sprintf(response, "E%s\n", strerror(errno));
	} else {
		sprintf(response, "A\n");
	}
	writeToFD(connectionfd, response);

	if (response[0] == 'E') return;

	int numRead;
	char buffer[512];
	while((numRead = read(datafd, buffer, 512)) > 0){
		write(filefd, buffer, numRead);
	}
}

void handleExit(int connectionfd){
	writeToFD(connectionfd, "A\n");
	printf("Child %d: Server child process exiting.\n", getpid());
	exit(0);
}

void handleRCD(int connectionfd, char* path){
	char response[PATH_MAX + 2] = { 0 };
	char* token = strtok(path, "\n");
	int changeDir = chdir(token);
	if (changeDir < 0){
		sprintf(response, "E%s\n", strerror(errno));
		writeToFD(connectionfd, response);
	} else {
		printf("cd to %s successful.\n", token);
		writeToFD(connectionfd, "A\n");
		fflush(stdout);
		fflush(stderr);
	}
}

void handleRLS(int datafd){
	int tempfd = dup(1);
	close(1);
	dup(datafd);
	int pid = fork();
	if (pid < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		exit(1);
	}
	if (pid == 0){
		execlp("ls", "ls", "-l", "-a", NULL);
		fprintf(stderr, "%s\n", strerror(errno));
	} else {
		wait(NULL);
	}
	dup2(tempfd, 1);
	close(tempfd);
}

int setUpDataConnectionServer(int connectionfd){
	struct sockaddr_in servAddr, connAddr;
	int datafd, listenfd;
	listenfd = socket(AF_INET, SOCK_STREAM, 0);
	if (listenfd < 0) {
		perror("socket");
		exit(1);
	}
	struct sockaddr_in emptyAddr;
	memset(&emptyAddr, 0, sizeof(emptyAddr));

	memset(&servAddr, 0, sizeof(servAddr));
	servAddr.sin_family = AF_INET;
	servAddr.sin_port = 0;
	servAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	
	char response[PATH_MAX+2] = { 0 };

	if (bind(listenfd, (struct sockaddr*) &servAddr, sizeof(struct sockaddr_in)) < 0){
		sprintf(response, "E%s\n", strerror(errno));
		writeToFD(connectionfd, response);
		return -1;
	}
	int len = sizeof(struct sockaddr_in);
	int err = getsockname(listenfd, (struct sockaddr*)&emptyAddr, &len);
	if (err != 0){
		sprintf(response, "E%s\n", strerror(errno));
		writeToFD(connectionfd, response);
		return -1;
	}

	int portNumber = ntohs(emptyAddr.sin_port);
	sprintf(response, "A%d\n", portNumber);

	if(listen(listenfd, BACKLOG) < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		exit(1);
	}

	writeToFD(connectionfd, response);
	datafd = accept(listenfd, (struct sockaddr*) &connAddr, &len);
	if (datafd < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		return -1;
	}
		
	return datafd;
}

int isDirectory(char* path){
	struct stat area, *s = &area;
	return ((lstat(path, s) == 0) && S_ISDIR (s->st_mode));
}

void writeToFD(int fd, char* message){
	if (write(fd, message, strlen(message)) < 0){
		perror("write");
		fflush(stderr);
		fflush(stdout);
	}
}

char* readFromFD(int fd, char* buffer){
	int numRead; int i = 0;
	while (numRead = read(fd, &buffer[i], 1) > 0, buffer[i] != '\n'){
		i++;
	}
	return buffer;
}
