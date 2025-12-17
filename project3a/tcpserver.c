
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#define MAX_PENDING 20
#define MAX_LINE 20

int extract_num(char* msg, int* num);


int main(int argc, char *argv[]) {
  
  if (argc != 2){
    fprintf(stderr, "ERROR: Incorrect number of arguments.\n");
    fflush(stderr);
    exit(1);
  }

  int port = atoi(argv[1]);
  char *hostAddr = "127.0.0.1";

  // setup passive open
  int s;
  if((s = socket(PF_INET, SOCK_STREAM, 0)) < 0) {
    perror("simplex-talk: socket");
    exit(1);
  }

  // configure the server address 
  struct sockaddr_in sin;
  sin.sin_family = AF_INET; 
  sin.sin_addr.s_addr = inet_addr(hostAddr);
  sin.sin_port = htons(port);
  // Set all bits of the padding field to 0
  memset(sin.sin_zero, '\0', sizeof(sin.sin_zero));

  // Bind the socket to the address 
  if((bind(s, (struct sockaddr*) & sin, sizeof(sin))) < 0) {
    perror("simplex-talk: bind");
    exit(1);
  }

  // connections can be pending if many concurrent client requests
  listen(s, MAX_PENDING);  

  // wait for connection, then receive and print text 
  int new_s;
  socklen_t len = sizeof(sin);
  int bytes_rec;
  while(1) {
    if((new_s = accept(s, (struct sockaddr *) &sin, &len)) < 0){
      perror("simplex-talk: accept");
      exit(1);
    }

    // recieve first message
    char msg_x[MAX_LINE];
    if ((bytes_rec = recv(new_s, msg_x, sizeof(msg_x) - 1, 0)) <= 0){
      perror("Failure in recv");
      close(new_s);
      continue;
    }
    msg_x[bytes_rec] = '\0';
    puts(msg_x);
    fflush(stdout);


    int x;
    if (extract_num(msg_x, &x) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    close(new_s);
    continue;
    }

    int y = x + 1;

    // send next message to the server
    char msg_y[MAX_LINE];
    sprintf(msg_y, "HELLO %d", y);
    send(new_s, msg_y, strlen(msg_y), 0);

    // recieve next message
    char msg_z[MAX_LINE];
    if ((bytes_rec = recv(new_s, msg_z, sizeof(msg_z) - 1, 0)) <= 0){
      perror("Failure in recv");
      close(new_s);
      continue;
    }
    msg_z[bytes_rec] = '\0';
    puts(msg_z);
    fflush(stdout);
    
    int z;
    if (extract_num(msg_z, &z) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    close(new_s);
    continue;
    }

    if (z != y + 1){
      fprintf(stderr, "ERROR: Incorrect incrementation.\n");
      fflush(stderr);
    }
    
    close(new_s);
  }

  return 0;
}




int extract_num(char* msg, int* num){

  char msg_copy[MAX_LINE];
  strcpy(msg_copy, msg);
  
  char* token;

  token = strtok(msg_copy, " ");
  if (token == NULL || strcmp(token, "HELLO") != 0){
    return -1;
  }

  token = strtok(NULL, " ");
  if (token == NULL){
    return -1;
  }

  *num = atoi(token);

  return 0;
}
