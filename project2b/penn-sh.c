/* include these header files to use their functions */
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include "tokenizer.h"

/* Macro to universaly define the size of the input.
 *
 * The compiler will replace all instances of this macro with the value.
 *
 * This helps avoid "magic numbers", which you should avoid in your code.
 */
#define INPUT_SIZE 1024

/* This is declared outside of main, so it is a global variable.
 *
 * This is the ONLY global variable you are allowed to use.
 *
 * You must ensure that this value is updated when appropriate.
 *
 * In general, avoid the use of global variables in any code you write.
 */
pid_t childPid = 0;
pid_t childPid1 = 0;
pid_t childPid2 = 0;


/* In C, you must declare the function before
 * it is used elsewhere in your program.
 *
 * By defining them at the top of the program, you avoid
 * implied declaration warnings (the compiler will guess that the return value is an int).
 *
 * This is normally implemented as a header (.h) file.
 *
 * You may choose to refactor this into a header file,
 * as long as you update your makefile correctly.
 */
void executeShell();
char **getCommandFromInput();
void killChildProcess();
void registerSignalHandlers();
void sigintHandler(int sig);
void writeToStdout(char *text);
void redirectionsSTDOUTtoFile(char *tokenAfter);
void redirectionsSTDINtoFile(char *tokenAfter);
int redirectionCount(char** commandArray, const char* direction, int *fileIndex);
void freeTokens(char **commandArray);
int isPipe(char **commandArray);
char** createArrayofTokensBeforePipe(char** commandArray);
char** createArrayofTokensAfterPipe(char** commandArray);
char** redirectionPipesReaderProcess(char ** commandArray);
char** redirectionPipesWriterProcess(char ** commandArray);

/* This is the main function.
 *
 * It will register the signal handlers via function call,
 * check for a timeout (for project1b),
 * and call `executeShell` in a loop indefinitely.
 *
 * DO NOT modify this function, it is correctly implemented for you.
 */
int main(int argc, char **argv) {
    registerSignalHandlers();

    int timeout = 0;
    if (argc == 2) {
        timeout = atoi(argv[1]);
    }

    if (timeout < 0) {
        writeToStdout("Invalid input detected. Ignoring timeout value.\n");
        timeout = 0;
    }

    while (1) {
        executeShell();
    }

    return 0;
}

/* Sends SIGKILL signal to the child process identified by `childPid`.
 *
 * It will check for system call errors and exit penn-shredder program if
 * there is an error.
 *
 * DO NOT modify this function, it is correctly implemented for you.
 */
void killChildProcess() {
    if (kill(childPid, SIGKILL) == -1) {
        perror("Error in kill");
        exit(EXIT_FAILURE);
    }
}


/* Signal handler for SIGINT.
 *
 * Kills the child process if childPid is non-zero.
 *
 * Takes no action if the child process does not exist.
 *
 * Takes no action on  parent process and its execution.
 *
 * When a user enters Control+C, this sends the SIGINT signal to the program.
 * If this function is registered to run on SIGINT, 
 * it will run the function body instead of the default behaviour.
 * Read the manual pages for signal (section 7) to see the default behaviour of all signals.
 *
 * DO NOT modify this function, it is correctly implemented for you.
 */
void sigintHandler(int sig) {
    if (childPid != 0) {
        killChildProcess();
    }
}


/* Registers SIGALRM and SIGINT handlers with corresponding functions.
 *
 * Checks for system call failure and exits program if
 * there is an error.
 *
 *
 * The SIGINT portion is implemented correctly for you.
 */
void registerSignalHandlers() {

    // register SIGINT handler
    if (signal(SIGINT, sigintHandler) == SIG_ERR) {
        perror("Error in signal");
        exit(EXIT_FAILURE);
    }

}

/* Prints the shell prompt and waits for input from user.
 *
 * It then creates a child process which executes the command.
 *
 * The parent process waits for the child and checks that
 * it was either signalled or exited.
 *
 * */
void executeShell() {
    char **commandArray;
    int status;
    char minishell[] = "penn-sh# ";
    writeToStdout(minishell);


    commandArray = getCommandFromInput();
    

    if (isPipe(commandArray) > 1){
        perror("Multiple pipes in command.");
        freeTokens(commandArray);
        free(commandArray);
        exit(EXIT_FAILURE);

    }else if (isPipe(commandArray) == 1){

        char** commandArray1 = createArrayofTokensBeforePipe(commandArray);
        char** commandArray2 = createArrayofTokensAfterPipe(commandArray);


        int fd[2];
        pipe(fd);

        // fork child 1
        childPid1 = fork();

        if (childPid1 < 0) {
            perror("Invalid fork");
            exit(EXIT_FAILURE);
        }

        if (childPid1 == 0) {

            char **args1 = redirectionPipesWriterProcess(commandArray1);
            close(fd[0]); // close read end
            dup2(fd[1], STDOUT_FILENO);

            if (execvp(args1[0], args1) == -1) {
                perror("Error in execvp");
                // free array and tokens before exiting on execve failure
                free(commandArray1);
                free(commandArray2);
                free(args1);
                freeTokens(commandArray);
                free(commandArray);
                exit(EXIT_FAILURE);
            }
        }

        // fork child 2
        childPid2 = fork();

        if (childPid2 < 0) {
            perror("Invalid fork");
            exit(EXIT_FAILURE);
        }

        if (childPid2 == 0) {

            char **args2 = redirectionPipesReaderProcess(commandArray2);
            close(fd[1]); // close write end
            dup2(fd[0], STDIN_FILENO);
            
            if (execvp(args2[0], args2) == -1) {
                perror("Error in execvp");
                // free array and tokens before exiting on execvp failure
                free(commandArray1);
                free(commandArray2);
                free(args2);
                freeTokens(commandArray);
                free(commandArray);
                exit(EXIT_FAILURE);
            }
        }


        // close both pipe ends in parent process
        close(fd[0]);
        close(fd[1]);

        int status1, status2;

        // wait for first child to complete
        if (waitpid(childPid1, &status1, 0) == -1) {
                perror("Error in child process termination");
                exit(EXIT_FAILURE);
        }

        // wait for second child to complete
        if (waitpid(childPid2, &status2, 0) == -1) {
                perror("Error in child process termination");
                exit(EXIT_FAILURE);
        }
            

    
        // reset childPIDs for correct signal handling
        childPid1 = 0;
        childPid2 = 0;
        

        // free array and tokens 
        free(commandArray1);
        free(commandArray2);
        freeTokens(commandArray);
        free(commandArray);



    } else if (commandArray != NULL) {
        
        childPid = fork();

        if (childPid < 0) {
            perror("Invalid fork");
            exit(EXIT_FAILURE);
        }

        if (childPid == 0) {

            // ignore SIGINT in child process to avoid race condition
            signal(SIGINT, SIG_DFL);

            char *args[INPUT_SIZE];
            int argCount = 0;


            for(int i = 0; commandArray[i] != NULL; i++){

                // handle out
                if (strcmp(commandArray[i], ">") == 0){

                    int fileOutIndex = -1;
                    int outCount = redirectionCount(commandArray, ">", &fileOutIndex);

                    if (outCount == 1){
                        if (commandArray[fileOutIndex] != NULL){
                           redirectionsSTDOUTtoFile(commandArray[fileOutIndex]); 

                           // skip file name
                           i++; 
                        }
                    }else {
                        perror("Invalid: Multiple standard output redirects");
                        exit(EXIT_FAILURE);
                    }



                }// handle in
                else if (strcmp(commandArray[i], "<") == 0){

                    int fileInIndex = -1;
                    int inCount = redirectionCount(commandArray, "<", &fileInIndex);

                    if (inCount == 1){
                        if (commandArray[fileInIndex] != NULL){
                           redirectionsSTDINtoFile(commandArray[fileInIndex]); 

                           // skip file name
                           i++; 
                        }
                    }else{
                        perror("Invalid: Multiple standard input redirects or redirect in invalid location");
                        exit(EXIT_FAILURE);
                    }
                }
                else{
                    args[argCount] = commandArray[i];
                    argCount++;
                }
            }

            // null terminate args
            args[argCount] = NULL;


            if (execvp(args[0], args) == -1) {
                perror("Error in execvp");
                // free array and tokens before exiting on execvp failure
                freeTokens(commandArray);
                free(commandArray);
                exit(EXIT_FAILURE);
            }


        } else {
            do {
                if (wait(&status) == -1) {
                    perror("Error in child process termination");
                    exit(EXIT_FAILURE);
                }
            } while (!WIFEXITED(status) && !WIFSIGNALED(status));


            // reset childPID for correct signal handling
            childPid = 0;   
        }

        // free array and tokens 
        freeTokens(commandArray);
        free(commandArray);
    }
    

}

/* Writes particular text to standard output.
 *
 * Exits penn-shredder if the system call `write` fails.
 *
 * DO NOT modify this function, it is correctly implemented for you.
 */
void writeToStdout(char *text) {
    if (write(STDOUT_FILENO, text, strlen(text)) == -1) {
        perror("Error in write");
        exit(EXIT_FAILURE);
    }
}

/* Reads input from standard input using `read` system call.
 * You are not permitted to use other functions like `fgets`.
 *
 * If the user enters Control+D from the keyboard,
 * penn-shredder exits immediately.
 *
 * If the user enters text followed by Control+D,
 * penn-shredder does not exit and does not report an error.
 *
 * Note specifically that Control+D represents End-Of-File (EOF).
 * This is not a character that can be read.  It just tells `read` that
 * there is no more data to read from the keyboard.
 *
 *
 * The string must be NULL-terminated.
 *
 */
char **getCommandFromInput() {
    
    char input[INPUT_SIZE];
    

    // get input
    ssize_t readVal = read(STDIN_FILENO, input, INPUT_SIZE - 1);

    // check for error in read
    if (readVal == -1){
        perror("Error in read.");
        exit(EXIT_FAILURE);
    }

    // check for CTRL + D entry
    if (readVal == 0){
        exit(EXIT_SUCCESS);
    }   

    // if empty, return null
    if (input[0] == '\n'){
        return NULL;
    }

    // null terminate string
    input[readVal - 1] = '\0';

    // create tokenizer and get the tokens 
    TOKENIZER *tokenizer = init_tokenizer(input);
    char **commandArray = malloc(INPUT_SIZE * sizeof(char *));

    // check if error occured in memory allocation
    if (commandArray == NULL){
        perror("Error in malloc.");
        exit(EXIT_FAILURE);
    }

    int argCount = 0;
    
    char *token = get_next_token(tokenizer);

    while (token != NULL){
        commandArray[argCount] = token;
        argCount++;

        token = get_next_token(tokenizer);
    }

    // null terminate for execvp
    commandArray[argCount] = NULL;

    // free the tokenizer
    free_tokenizer(tokenizer);

    return commandArray;
  
}



void redirectionsSTDOUTtoFile(char *tokenAfter){

    int newOut = open(tokenAfter, O_WRONLY | O_CREAT | O_TRUNC , 0644);
        
        if (newOut == -1){
            perror("Failure in open for output file");
            exit(EXIT_FAILURE);
        }


        dup2(newOut, STDOUT_FILENO); 
        close(newOut);

}


void redirectionsSTDINtoFile(char* tokenAfter){

    int newIn = open(tokenAfter, O_RDONLY);

        if (newIn == -1){
            perror("Invalid standard input redirect");
            exit(EXIT_FAILURE);
        }

        dup2(newIn, STDIN_FILENO); 
        close(newIn);

}


int redirectionCount(char** commandArray, const char* direction, int *fileIndex){

    int dirCount = 0;

    for (int i = 0; commandArray[i] != NULL; i++){
        if (strcmp(commandArray[i], direction) == 0){
            dirCount++;

            if (dirCount == 1){
                *fileIndex = i + 1;
            }
        }
    }

    return dirCount;

}

/*
* Free the memory allocated when calling get_next_token
*/
void freeTokens(char **commandArray){
    for (int i = 0; commandArray[i] != NULL; i++){
        free(commandArray[i]);
        
    }
}


int isPipe(char **commandArray){

    int count = 0;

    for (int i = 0; commandArray[i] != NULL; i++){
        if (strcmp(commandArray[i], "|") == 0){
            count++;
        }
    }

    return count;
}


char** createArrayofTokensBeforePipe(char** commandArray){

    char **beforePipe = malloc(INPUT_SIZE * sizeof(char *));

    // check if error occured in memory allocation
    if (beforePipe == NULL){
        perror("Error in malloc.");
        exit(EXIT_FAILURE);
    }

    int argCount = 0;

    for (int i = 0; commandArray[i] != NULL; i++){
        if (strcmp(commandArray[i], "|") == 0){
            break;
        }

        beforePipe[argCount] = commandArray[i];
        argCount++;
        
    }

    // null terminate
    beforePipe[argCount] = NULL;

    return beforePipe;

}

char** createArrayofTokensAfterPipe(char** commandArray){

    char **afterPipe = malloc(INPUT_SIZE * sizeof(char *));

    // check if error occured in memory allocation
    if (afterPipe == NULL){
        perror("Error in malloc.");
        exit(EXIT_FAILURE);
    }

    int argCount = 0;

    int pipeFound = 0; 

    for (int i = 0; commandArray[i] != NULL; i++){
        if (strcmp(commandArray[i], "|") == 0){
            pipeFound = 1;
            continue;
        }

        if (pipeFound == 1){
            afterPipe[argCount] = commandArray[i];
            argCount++;
        }
        
    }

    afterPipe[argCount] = NULL;

    return afterPipe;

}

char** redirectionPipesWriterProcess(char ** commandArray){
    
    char** args = malloc(INPUT_SIZE * sizeof(char *));

    int argCount = 0;


    for(int i = 0; commandArray[i] != NULL; i++){

        // handle out
        if (strcmp(commandArray[i], ">") == 0){
            perror("Invalid command before pipe");
            exit(EXIT_FAILURE);

        }// handle in
        else if (strcmp(commandArray[i], "<") == 0){

            int fileInIndex = -1;
            int inCount = redirectionCount(commandArray, "<", &fileInIndex);

            if (inCount == 1){
                if (commandArray[fileInIndex] != NULL){
                   redirectionsSTDINtoFile(commandArray[fileInIndex]); 

                   // skip file name
                   i++; 
                }
            }else{
                perror("Invalid: Multiple standard input redirects or redirect in invalid location");
                exit(EXIT_FAILURE);
            }
        }
        else{
            args[argCount] = commandArray[i];
            argCount++;
        }
    }

    // null terminate args
    args[argCount] = NULL;


    return args;


}

char** redirectionPipesReaderProcess(char ** commandArray){
    
    char** args = malloc(INPUT_SIZE * sizeof(char *));

    int argCount = 0;


    for(int i = 0; commandArray[i] != NULL; i++){

        // handle out
        if (strcmp(commandArray[i], ">") == 0){

            int fileOutIndex = -1;
            int outCount = redirectionCount(commandArray, ">", &fileOutIndex);

            if (outCount == 1){
                if (commandArray[fileOutIndex] != NULL){
                   redirectionsSTDOUTtoFile(commandArray[fileOutIndex]); 

                   // skip file name
                   i++; 
                }
            }else {
                perror("Invalid: Multiple standard output redirects");
                exit(EXIT_FAILURE);
            }



        }// handle in
        else if (strcmp(commandArray[i], "<") == 0){
            perror("Invalid command after pipe");
            exit(EXIT_FAILURE);
        }
        else{
            args[argCount] = commandArray[i];
            argCount++;
        }
    }

    // null terminate args
    args[argCount] = NULL;

    return args;

}






