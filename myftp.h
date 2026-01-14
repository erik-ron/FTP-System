#ifndef MYFTP_H
#define MYFTP_H

#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <wait.h>
#include <limits.h>
#include <ctype.h>
#include <sys/stat.h>
#include <fcntl.h>

#define DEFAULT_PORT "38109"
#define BACKLOG 4

void server(const char* port);
int setUpDataConnectionServer(int connectionfd);
void handleExit(int connectionfd);
void handleGet(int filefd, int datafd, char* path);
void handleRCD(int connectionfd, char* path);
void handleRLS(int datafd);
void handlePut(int connectionfd, int datafd, char* path);
int isDirectory(char* path);

void clientConnection(char* portNum, char* name);
void doExit(int connectionfd);
void doLS();
void doRLS(int connectionfd, char* name);
void doCD(char* path);
void doRCD(char* path, int connectionfd);
void doGet(int connectionfd, char* name, char* path);
void doShow(int connectionfd, char* name, char* path);
void doPut(int connectionfd, char* name, char* path);
int setUpDataConnectionClient(char* name, char* dataPortNum);
void writeToFD(int connectionfd, char* message);
char* readFromFD(int connectionfd, char* buffer);
#endif
