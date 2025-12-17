#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <fcntl.h>

#include <sys/socket.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#define MAX_PENDING 20
#define MAX_LINE 20
#define MAX_CLIENT 100


typedef struct {
  int fd;
  bool first;
  bool second;
  int x;
} client_state;

int extract_num(char* msg, int* num);
int handle_first_shake(int new_s, client_state *cs);
int handle_second_shake(int new_s, client_state *cs);
void reset_client(client_state *cs);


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

  // initialize struct 
  client_state client_states[MAX_CLIENT];
  for (int i = 0; i < MAX_CLIENT; i++){
    client_states[i].fd = -1;
    client_states[i].first = false;
    client_states[i].second = false;
    client_states[i].x = 0;
  }

  // set up file descriptors
  fd_set all_fd_set;
  fd_set read_set;

  FD_ZERO(&all_fd_set);
  FD_SET(s, &all_fd_set);
  int max_fd = s;
  fcntl(s, F_SETFL, O_NONBLOCK);

  // wait for connection, then receive and print text 
  int new_s;
  socklen_t len = sizeof(sin);
  while(1) {

    FD_ZERO(&read_set);
    read_set = all_fd_set;

    // select for readable fds
    int ready = select(max_fd + 1, &read_set, NULL, NULL, NULL);
    if (ready < 0){
      perror("Error in select.");
      continue;
    }else if (ready == 0){
      continue;
    }

    // scan through file descriptors
    for (int fd = 0; fd <= max_fd; fd++){
      // check if in read set
      if (!FD_ISSET(fd, &read_set)){
        continue;
      }

      // if listening socket
      if (fd == s){

        // accept incoming connection
        if((new_s = accept(s, (struct sockaddr *) &sin, &len)) < 0){
          perror("simplex-talk: accept");
          continue;
        }

        // store in an unused client_state
        for (int i = 0; i < MAX_CLIENT; i++){
          if (client_states[i].fd < 0){
            client_states[i].fd = new_s;
            break;
          }
        }

        // set socket to non-blocking and add to all set
        FD_SET(new_s, &all_fd_set);
        fcntl(new_s, F_SETFL, O_NONBLOCK);

        // update highest file descriptor
        if (new_s > max_fd){
          max_fd = new_s;
        }

        //return to beginnning to loop to filter in this socket
        continue;

      }else{ //if client socket

        // find client state for this socket
        client_state *cs = NULL;
        for (int i = 0; i < MAX_CLIENT; i++){
          if (client_states[i].fd == fd){
            cs = &client_states[i];
            break;
          }
        }

        if (!cs->first){
          if (handle_first_shake(fd, cs) < 0){
            close(fd);
            FD_CLR(fd, &all_fd_set);
            reset_client(cs);
          }
          // get next message 
          continue;
        }
        
        int z;
        if (!cs->second){
          if ((z = handle_second_shake(fd, cs)) < 0){
            close(fd);
            FD_CLR(fd, &all_fd_set);
            reset_client(cs);
            continue;
          }
          if (z != cs->x + 2){
            fprintf(stderr, "ERROR: Incorrect incrementation.\n");
            fflush(stderr);
            close(fd);
            FD_CLR(fd, &all_fd_set);
            reset_client(cs);
            continue;
          }
        }

        // if both handshakes complete
        if (cs->first && cs->second){
          close(fd);
          FD_CLR(fd, &all_fd_set);
          reset_client(cs);
        }
      }
    }
  }

  return 0;
}

int handle_first_shake(int new_s, client_state *cs){
  int bytes_rec;
  // recieve first message
  char msg_x[MAX_LINE];
  if ((bytes_rec = recv(new_s, msg_x, sizeof(msg_x) - 1, 0)) <= 0){
    perror("Failure in recv");
    return -1;
  }
  msg_x[bytes_rec] = '\0';
  puts(msg_x);
  fflush(stdout);

  int x;
  if (extract_num(msg_x, &x) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    return -1;
  }

  cs->x = x;
  int y = x + 1;

  // send next message to the client
  char msg_y[MAX_LINE];
  sprintf(msg_y, "HELLO %d", y);
  send(new_s, msg_y, strlen(msg_y), 0);

  cs->first = true;

  return 0;  

}

int handle_second_shake(int new_s, client_state *cs){
  int bytes_rec;
  // recieve next message
  char msg_z[MAX_LINE];
  if ((bytes_rec = recv(new_s, msg_z, sizeof(msg_z) - 1, 0)) <= 0){
    perror("Failure in recv");
    return -1;
  }

  msg_z[bytes_rec] = '\0';
  puts(msg_z);
  fflush(stdout);
  
  int z;
  if (extract_num(msg_z, &z) < 0){
    fprintf(stderr, "ERROR: Incorrect message format.\n");
    fflush(stderr);
    return -1;
  }

  cs->second = true;

  return z;

}


void reset_client(client_state *cs){
  cs -> fd = -1;
  cs-> first = false;
  cs-> second = false;
  cs-> x = 0;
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
