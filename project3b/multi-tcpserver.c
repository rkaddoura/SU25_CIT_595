
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#define MAX_PENDING 20
#define MAX_LINE 20
#define MAX_THREAD 100

int extract_num(char* msg, int* num);
void *handshake(void *arg);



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
  pthread_t tids[MAX_THREAD];
  int thread_count = 0;
  socklen_t len = sizeof(sin);
  while(1) {

    int *new_s = malloc(sizeof(int));
    // check if error occured in memory allocation
    if (new_s == NULL){
        perror("Error in malloc.");
        exit(EXIT_FAILURE);
    }

    if((*new_s = accept(s, (struct sockaddr *) &sin, &len)) < 0){
      perror("simplex-talk: accept");
      free(new_s);
      exit(1);
    }


    if (pthread_create(&tids[thread_count], NULL, handshake, new_s) != 0){
      perror("Error in thread creation");
      free(new_s);
      exit(1);
    }

    if (pthread_detach(tids[thread_count]) != 0){
      perror("Error in thread detachment");
      free(new_s);
      exit(1);
    }

    thread_count++; 
  }

  return 0;
}


void *handshake(void *arg){

  int new_s = *((int*) arg);

  int bytes_rec;
  // recieve first message
  char msg_x[MAX_LINE];
  if ((bytes_rec = recv(new_s, msg_x, sizeof(msg_x) - 1, 0)) <= 0){
    perror("Failure in recv");
    close(new_s);
    free(arg);
    return NULL;
  }
  msg_x[bytes_rec] = '\0';
  puts(msg_x);
  fflush(stdout);


  int x;
  if (extract_num(msg_x, &x) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    close(new_s);
    free(arg);
    return NULL;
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
    free(arg);
    return NULL;
  }
  msg_z[bytes_rec] = '\0';
  puts(msg_z);
  fflush(stdout);
  
  int z;
  if (extract_num(msg_z, &z) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    close(new_s);
    free(arg);
    return NULL;
  }

  if (z != y + 1){
    fprintf(stderr, "ERROR: Incorrect incrementation.\n");
    fflush(stderr);
  }

  free(arg);
  close(new_s);
  pthread_exit(NULL);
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
