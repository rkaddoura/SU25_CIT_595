#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#define MAX_LINE 20

int extract_num(char* msg, int* num);


int main (int argc, char *argv[]) {

  if (argc != 4){
    fprintf(stderr, "ERROR: Incorrect number of arguments.\n");
    fflush(stderr);
    exit(1);
  }

  // create variables for 3 inputs 
  char* host_addr = argv[1];
  int port = atoi(argv[2]);
  char* x = argv[3];

  // open a socket
  int s;
  if((s = socket(PF_INET, SOCK_STREAM, 0)) < 0){
    perror("simplex-talk: socket");
    exit(1);
  }

  // config the server address
  struct sockaddr_in sin;
  sin.sin_family = AF_INET; 
  sin.sin_addr.s_addr = inet_addr(host_addr);
  sin.sin_port = htons(port);
  // Set all bits of the padding field to 0
  memset(sin.sin_zero, '\0', sizeof(sin.sin_zero));

  // connect to the server
  if(connect(s, (struct sockaddr *) &sin, sizeof(sin))< 0){
    perror("simplex-talk: connect");
    close(s);
    exit(1);
  }


  // allocate memory for message to be sent   
  char msg_x[MAX_LINE];

  // send initial message to the server
  sprintf(msg_x, "HELLO %s", x);
  send(s, msg_x, strlen(msg_x), 0);

  // recieve next message
  char msg_y[MAX_LINE];
  int bytes_rec;
  if ((bytes_rec = recv(s, msg_y, sizeof(msg_y) - 1, 0)) <= 0){
      perror("Failure in recv");
      close(s);
      exit(1);
    }
  msg_y[bytes_rec] = '\0';
  puts(msg_y);
  fflush(stdout);

  // get int value
  int y;
  if (extract_num(msg_y, &y) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    close(s);
    exit(1);
  }


  // validate input
  if (y != atoi(x) + 1){
    fprintf(stderr, "ERROR: Incorrect incrementation.\n");
    fflush(stderr);
    close(s);
    exit(1);
  }

  // send next message
  int z = y + 1;
  char msg_z[MAX_LINE];
  sprintf(msg_z, "HELLO %d", z);
  send(s, msg_z, strlen(msg_z), 0);

  close(s);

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







