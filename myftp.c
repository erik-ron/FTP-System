#include "myftp.h"

int main(int argc, char const *argv[]){
	if (argv[1] == NULL || argv[2] == NULL){
		printf("Usage: ./myftp <port> <hostname | IP Address>\n");
		exit(1);
	}
	clientConnection((char*)argv[1], (char*) argv[2]);
}

void clientConnection(char* portNum, char* name){
	int socketfd;
	struct addrinfo hints, *actualdata;
	
	memset(&hints, 0, sizeof(hints));
	int err;

	hints.ai_socktype = SOCK_STREAM;
	hints.ai_family = AF_INET;
	
	err = getaddrinfo(name, portNum, &hints, &actualdata);
	if (err != 0){
		fprintf(stderr, "Error: %s\n", gai_strerror(err));
		exit(1);
	}

	socketfd = socket(actualdata->ai_family, actualdata->ai_socktype, 0);
	
	if (socketfd < 0){
		perror("socket");
		exit(1);
	}

	if (connect(socketfd, actualdata->ai_addr, actualdata->ai_addrlen) < 0){
		perror("connect");
		exit(1);
	}
	
	printf("Connected to server %s\n", name);
	while(1){ 
		printf("MYFTP> ");
		fflush(stdout);
		char buf[PATH_MAX + 2] = { 0 };
		int i = 0;
		int numRead;
		while (numRead = read(0, &buf[i], 1) > 0, buf[i] != '\n'){
			i++;	
		}
		char* whitespace = " \t\v\n\r\f";
		
		char* token = strtok(buf, whitespace);
		if (token == NULL) continue;

		for (int j = 0; token[j]; j++){
			token[j] = tolower(token[j]);
		}

		if (strcmp(token, "exit") == 0){
			doExit(socketfd);
			exit(1);

		} else if (strcmp(token, "ls") == 0){
			doLS();

		} else if (strcmp(token, "rls") == 0){
			printf("Read command 'rls' from client.\n");
			doRLS(socketfd, name);

		} else if (strcmp(token, "cd") == 0){
			token = strtok(NULL, whitespace);
			if (token == NULL) printf("User error. Expected a <pathname> parameter after 'cd'.\n");
			else doCD(token);
		
		} else if (strcmp(token, "rcd") == 0){
			token = strtok(NULL, whitespace);	
			if (token == NULL) printf("User error. Expected a <pathname> parameter after 'rcd'.\n");
			else doRCD(token, socketfd);

		} else if (strcmp(token, "get") == 0){
			token = strtok(NULL, whitespace);
			if (token == NULL) printf("User error. Expected a <pathname> parameter after 'get'.\n");
			else doGet(socketfd, name, token);

		} else if (strcmp(token, "put") == 0) {
			token = strtok(NULL, whitespace);
			if (token == NULL) printf("User error. Expected a <pathname> parameter after 'put'.\n");
			else doPut(socketfd, name, token);

		} else if (strcmp(token, "show") == 0) {
			token = strtok(NULL, whitespace);
			if (token == NULL) printf("User error. Expected a <pathname> parameter after 'show'.\n");
			else doShow(socketfd, name, token);

		} else {
			printf("Command '%s' is unknown - ignored.\n", token);
		}
	}
}

void doExit(int connectionfd){
	writeToFD(connectionfd, "Q\n");

	char response[PATH_MAX+2] = { 0 };
	readFromFD(connectionfd, response);
	if (strcmp(response, "A\n") == 0){
		exit(0);
	}
	return;
}

void doLS(){
	int pipefd[2];
	if (pipe(pipefd) < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		return;
	}

	int pid = fork();
	if (pid < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		return;
	} else if (pid == 0){
		close(pipefd[0]);
		dup2(pipefd[1], 1);
		close(pipefd[1]);
		execlp("ls", "ls", "-la", (char*)NULL);
		fprintf(stderr, "%s\n", strerror(errno));
	}

	int pid2 = fork();
	if (pid2 < 0){
		fprintf(stderr, "%s\n", strerror(errno));
		return;
	} else if (pid2 == 0){	
		close(pipefd[1]);
		dup2(pipefd[0], 0);
		close(pipefd[0]);
		execlp("more", "-20", NULL);
		fprintf(stderr, "%s\n", strerror(errno));
	} else {
		close(pipefd[0]);
		close(pipefd[1]);

		wait(NULL);
		wait(NULL);
	}
	return;
}

void doRLS(int connectionfd, char* name){

	writeToFD(connectionfd, "D\n");

	char buf[PATH_MAX] = { 0 };	
	readFromFD(connectionfd, buf);

	if (buf[0] = 'A'){
		int i = 0;
		char* dataPortNum = strtok(buf+1, "\n");

		int datafd = setUpDataConnectionClient(name, dataPortNum);

		writeToFD(connectionfd, "L\n");
		
		char response[PATH_MAX + 2] = { 0 };
		readFromFD(connectionfd, response);
		
		if (response[0] == 'E'){
			printf("Error with rls: %s\n", response);
			return;
		}
		int tempfd = dup(0);
		close(0);
		dup(datafd);
		int pid = fork();

		if (pid < 0){
			fprintf(stderr, "%s\n", strerror(errno));
			exit(1);
		}
		if (pid == 0){
			execlp("more", "-20", NULL);
			fprintf(stderr, "%s\n", strerror(errno));
		} else {
			wait(NULL);
		}
		dup2(tempfd, 0);
		close(tempfd);
		close(datafd);
		return;

	} else {
		fprintf(stderr, "Error from server: %s\n", buf+1);
	}
}

void doCD(char* path){
	int changePath = chdir(path);
	if(changePath < 0){
		fprintf(stderr, "Change directory: %s\n", strerror(errno));
		return;
	}
	printf("cd to %s successful.\n", path);
}

void doRCD(char* path, int connectionfd){
	char command[PATH_MAX + 2] = { 0 };
	sprintf(command, "C%s\n", path);

	writeToFD(connectionfd, command);

	char response[PATH_MAX + 2] = { 0 };
	readFromFD(connectionfd, response);
		
	if (response[0] == 'E') printf("Error from server: %s\n", response+1);
	return;
}

void doGet(int connectionfd, char* name, char* path){
	int filefd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0666);
      	if (filefd < 0){
		fprintf(stderr, "Error: %s\n", strerror(errno));
		return;
	}

	writeToFD(connectionfd, "D\n");

	char buf[PATH_MAX] = { 0 };
	readFromFD(connectionfd, buf);

	if (buf[0] = 'A'){
		char* dataPortNum = strtok(buf+1, "\n");

		int datafd = setUpDataConnectionClient(name, dataPortNum);

		char GCommand[PATH_MAX + 2] = { 0 };
		sprintf(GCommand, "G%s\n", path);

		writeToFD(connectionfd, GCommand);

		char response[PATH_MAX + 2] = { 0 };
		readFromFD(connectionfd, response);

		if (response[0] == 'E'){
			printf("'get' failed with Error: %s\n", response+1);
			return;
		} else {
			int numRead;
			char buffer[512];

			while((numRead = read(datafd, buffer, 512)) > 0){
				write(filefd, buffer, numRead);
			}
			close(filefd);
		}
		
	} else {
		fprintf(stderr, "Error from server: %s\n", buf+1);
	}
	
}

void doShow(int connectionfd, char* name, char* path){	
	writeToFD(connectionfd, "D\n");
	
	char buf[PATH_MAX + 2] = { 0 };
	readFromFD(connectionfd, buf);

	if (buf[0] = 'A'){
		int i = 0;
		char* dataPortNum = strtok(buf+1, "\n");

		int datafd = setUpDataConnectionClient(name, dataPortNum);

		char GCommand[PATH_MAX + 2] = { 0 };
		sprintf(GCommand, "G%s\n", path);
		writeToFD(connectionfd, GCommand);

		char response[PATH_MAX + 2] = { 0 };
		readFromFD(connectionfd, response);

		if (response[0] == 'E'){
			printf("'show' failed with Error: %s\n", response+1);
			return;
		}
		int tempfd = dup(0);
		close(0);
		dup(datafd);
		int pid = fork();

		if (pid < 0){
			fprintf(stderr, "%s\n", strerror(errno));
			exit(1);
		}
		if (pid == 0){
			execlp("more", "-20", NULL);
			fprintf(stderr, "%s\n", strerror(errno));
		} else {
			wait(NULL);
		}
		dup2(tempfd, 0);
		close(tempfd);
		close(datafd);
		return;

	} else {
		fprintf(stderr, "Error from server: %s\n", buf+1);
	}

}
void doPut(int connectionfd, char* name, char* path){
	if (isDirectory(path)){
		printf("Path is a directory. Command Ignored.\n");
		return;
	}
	int filefd = open(path, O_RDONLY);
	if (filefd < 0){
		fprintf(stderr, "Error: %s\n", strerror(errno));
		return;
	}
	writeToFD(connectionfd, "D\n");

	char buf[PATH_MAX + 2] = { 0 };
	readFromFD(connectionfd, buf);

	if (buf[0] = 'A'){
		char* dataPortNum = strtok(buf+1, "\n");

		int datafd = setUpDataConnectionClient(name, dataPortNum);

		char PCommand[PATH_MAX + 2] = { 0 };
		sprintf(PCommand, "P%s\n", path);
		writeToFD(connectionfd, PCommand);

		char response[PATH_MAX + 2] = { 0 };
		readFromFD(connectionfd, response);

		if (response[0] == 'E'){
			printf("'put' failed with Error: %s\n", response+1);
			return;
		} else {
			int numRead;
			char buffer[512];
			while((numRead = read(filefd, buffer, 512)) > 0){
				write(datafd, buffer, numRead);
			}
			close(datafd);
			close(filefd);
		}
		
	} else {
		fprintf(stderr, "Error from server: %s\n", buf+1);
	}
}

int setUpDataConnectionClient(char* name, char* dataPortNum){
	
	int datafd;

	struct addrinfo hints, *actualdata;
	
	memset(&hints, 0, sizeof(hints));
	int err;

	hints.ai_socktype = SOCK_STREAM;
	hints.ai_family = AF_INET;
	
	err = getaddrinfo(name, dataPortNum, &hints, &actualdata);
	if (err != 0){
		fprintf(stderr, "Error: %s\n", gai_strerror(err));
		exit(1);
	}

	datafd = socket(actualdata->ai_family, actualdata->ai_socktype, 0);
	if (datafd < 0){
		perror("socket");
		exit(1);
	}
	if (connect(datafd, actualdata->ai_addr, actualdata->ai_addrlen) < 0){
		perror("connect");
		exit(1);
	}
	return datafd;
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

int isDirectory(char* path){
	struct stat area, *s = &area;
	return ((lstat(path, s) == 0) && S_ISDIR (s->st_mode));
}
