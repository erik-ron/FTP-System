CC = cc
all: myftp myftpserve

myftp: myftp.o
	${CC} -o myftp myftp.o

myftpserve: myftpserve.o
	${CC} -o myftpserve myftpserve.o

myftp.o: myftp.c myftp.h
myftpserve.o: myftpserve.c myftp.h
