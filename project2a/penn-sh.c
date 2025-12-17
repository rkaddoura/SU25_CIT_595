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
void alarmHandler(int sig);
void executeShell(int timeout);
char *getCommandFromInput();
void killChildProcess();
void registerSignalHandlers();
void sigintHandler(int sig);
void writeToStdout(char *text);
int getTokensFromInput(TOKENIZER *tokenizer, char *args[]);
void redirect(char *tokens[]);
void freeTokens(char *args[], int n);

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
        executeShell(timeout);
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

/* Signal handler for SIGALRM.
 *
 * It should kill the child process.
 *
 * It should then print out penn-shredder's catchphrase to standard output.
 *
 * If no child process currently exists, it should take no action.
 *
 * TODO: implement in project1b.
 */
void alarmHandler(int sig) {

    // check if child process current exists
    if (childPid != 0){

        // kill child process
        killChildProcess();

        // print catchphrase
        char timeOutPhrase[] = "Bwahaha ... tonight I dine on turtle soup\n";
        writeToStdout(timeOutPhrase);  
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
 * TODO: implement the SIGALRM portion in project1b.
 *
 * The SIGINT portion is implemented correctly for you.
 */
void registerSignalHandlers() {

    // register SIGINT handler
    if (signal(SIGINT, sigintHandler) == SIG_ERR) {
        perror("Error in signal");
        exit(EXIT_FAILURE);
    }

    // register SIGALRM handler
    if (signal(SIGALRM, alarmHandler) == SIG_ERR) {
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
void executeShell(int timeout) {
    char *command;
    int status;
    char minishell[] = "penn-sh# ";
    writeToStdout(minishell);


    command = getCommandFromInput();
    

    if (command != NULL) {

        // start timer for child
        alarm(timeout);

        // create tokenizer and get the tokens 
        TOKENIZER *tokenizer = init_tokenizer(command);
        char *tokens[INPUT_SIZE];
        int argCount = getTokensFromInput(tokenizer, tokens);
        
        childPid = fork();

        if (childPid < 0) {
            perror("Error in creating child process");
            exit(EXIT_FAILURE);
        }

        if (childPid == 0) {

            // ignore SIGINT in child process to avoid race condition
            signal(SIGINT, SIG_DFL);

            // if there are no arguemnts, exit 
            if (argCount == 0){
                // free memory and tokenizer before exiting
                free(command);
                free_tokenizer(tokenizer);
                freeTokens(tokens, argCount);
                return;
            }

            redirect(tokens);

            // remove nulls to make arguemnts list 
            char *args[INPUT_SIZE];

            int j = 0;
            for (int i = 0; i < argCount; i++){
                if (tokens[i] != NULL){
                    args[j] = tokens[i];
                    j++;
                }
            }

            args[j] = NULL;


            if (execvp(args[0], args) == -1) {
                perror("Error in execvp");
                // free memory and tokenizer before exiting on execve failure
                free(command);
                free_tokenizer(tokenizer);
                freeTokens(tokens, argCount);
                exit(EXIT_FAILURE);
            }


        } else {
            do {
                if (wait(&status) == -1) {
                    perror("Error in child process termination");
                    exit(EXIT_FAILURE);
                }
            } while (!WIFEXITED(status) && !WIFSIGNALED(status));

            // cancel child alarm if child finishes before the timeout
            alarm(0);

            // reset childPID for correct signal handling
            childPid = 0;

            
        }
        // free the memory allocated for command
        free(command);

        // free tokenizer created
        free_tokenizer(tokenizer);
        freeTokens(tokens, argCount);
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
char *getCommandFromInput() {
    
    char input[INPUT_SIZE];
    char *cleaned = NULL;
    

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

    // null terminate the string
    input[readVal - 1] = '\0';

    int inputLength = strlen(input);

    // allocate memory for input without whitespace
    cleaned = malloc(inputLength + 1); 

    // check if error occured in memory allocation
    if (cleaned == NULL){
        perror("Error in malloc.");
        exit(EXIT_FAILURE);
    }

    // copy over input to malloced space
    for (int i = 0; i <= inputLength; i++){
        cleaned[i] = input[i];
    }

    // return the cleaned input
    return cleaned;
  
}

/*
* Creates a list of toekns from the given string
*/

int getTokensFromInput(TOKENIZER *tokenizer, char *args[]){

    int argCount = 0;
    
    char *token = get_next_token(tokenizer);

    while (token != NULL){
        args[argCount] = token;
        argCount++;

        token = get_next_token(tokenizer);
    }

    // null terminate for execvp
    args[argCount] = NULL;

    return argCount;
}

/*
* Handles redirection parsing and cleanup. 
*/
void redirect(char *tokens[]){

    // parse tokens for file input and output redirection
    int fileOutIndex = -1;
    int outCount = 0;

    int fileInIndex = -1;
    int inCount = 0;

    for (int i = 0; tokens[i] != NULL; i++){
        if (strcmp(tokens[i], ">") == 0){
            outCount++;

            if (fileOutIndex == -1){
                fileOutIndex = i;
            }
        }

        if (strcmp(tokens[i], "<") == 0){
            inCount++;

            if (fileInIndex == -1){
                fileInIndex = i;
            }
        }
    }

    // check for multiple redirection of same type
    if (outCount > 1){
        perror("Invalid: Multiple standard output redirects");
        exit(EXIT_FAILURE);
    }

    if (inCount > 1){
        perror("Invalid: Multiple standard input redirects or redirect in invalid location");
        exit(EXIT_FAILURE);
    }


    
    // if file was found
    if (fileOutIndex != -1 && tokens[fileOutIndex] != NULL && tokens[fileOutIndex + 1] != NULL){
        char *fileOutName = tokens[fileOutIndex +1];

        int newOut = open(fileOutName, O_WRONLY | O_CREAT | O_TRUNC , 0644);
        
        if (newOut == -1){
            perror("Failure in open for output file");
            exit(EXIT_FAILURE);
        }

        dup2(newOut, STDOUT_FILENO); 
        close(newOut);


        // remove redirection symbol and file name and free the memory
        free(tokens[fileOutIndex]);
        free(tokens[fileOutIndex + 1]);
        tokens[fileOutIndex] = NULL;
        tokens[fileOutIndex + 1] = NULL;


    }
    
    // if file was found
    if (fileInIndex != -1 && tokens[fileInIndex] != NULL && tokens[fileInIndex + 1] != NULL){
        char *fileInName = tokens[fileInIndex +1];

        int newIn = open(fileInName, O_RDONLY);

        if (newIn == -1){
            perror("Invalid standard input redirect");
            exit(EXIT_FAILURE);
        }

        dup2(newIn, STDIN_FILENO); 
        close(newIn);

        // remove redirection symbol and file name and free the memory
        free(tokens[fileInIndex]);
        free(tokens[fileInIndex + 1]);
        tokens[fileInIndex] = NULL;
        tokens[fileInIndex + 1] = NULL;

    }

}


/*
* Free the memory allocated when calling get_next_token
*/
void freeTokens(char *tokens[], int n){
    for (int i = 0; i < n; i++){
        if (tokens[i] != NULL){
            free(tokens[i]);
        }
        
    }
}
