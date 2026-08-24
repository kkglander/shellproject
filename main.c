
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <ctype.h>


int tokenize(char *buf, char ***tokens_ptr) {
    int j = 0, count = 0, size = 8;
    char c;
    char *tok = malloc(sizeof(char) * 64);
    char **tokens = *tokens_ptr;

    for(int i = 0; i < 128; i++) {
        c = buf[i];

        if (c == '\0') {
            break;
        } else if(c == ' ' || c == '\t' || c == '\n') {
            if(j == 0) continue;

            tok[j] = '\0';
            tokens[count] = malloc(sizeof(char) * (j+1));
            strcpy(tokens[count], tok);
            
            j = 0;
            count++;

            if (count >= size) {
                size *= 2;
                tokens = realloc(tokens, sizeof(char * ) * size);
                *tokens_ptr = tokens;
            }
        } else if (c == '>' || c == '<' || c == '|') {
            if (j > 0) {//then we know that we were parsing a token when we hit this, i.e. theres no whitespace inbetween the leading token and this one
                tok[j] = '\0';
                tokens[count] = malloc(sizeof(char) * (j+1));
                strcpy(tokens[count], tok);
                j = 0;
                count++;

                if (count >= size) {
                    size *= 2;
                    tokens = realloc(tokens, sizeof(char * ) * size);
                    *tokens_ptr = tokens;
                }
            }  

            if (!isspace(buf[i+1])) {//then we know there is no whitespace between this token and the next meaning we need to do the job it would have
                tok[0] = c;
                tok[1] = '\0';
                tokens[count] = malloc(sizeof(char) * 2);
                strcpy(tokens[count], tok);
                j = 0;
                count++;
                if (count >= size) {
                    size *= 2;
                    tokens = realloc(tokens, sizeof(char * ) * size);
                    *tokens_ptr = tokens;
                }
            } else tok[j++] = c;// if there is a whitespace we can let it do what it needs to do
        } else {
            tok[j++] = c;
        }
    }

    tokens[count] = NULL;
    
    return count;
}


int main() {
    char buf[128];
    char *tok;
    char **tokens;
    int capacity=8;
    int count;
    int pid;
    char *infile = NULL, *outfile = NULL;
    int j = 0;

    tokens = malloc(sizeof(char *) * 8);
    
    while(1) {
        printf("> ");
        if (fgets(buf, sizeof(buf), stdin) == NULL) continue;

        count = 0;
        count = tokenize(buf, &tokens);

        if (count == 0) continue;
        else if(strcmp(tokens[0], "cd") == 0) {
            if (!tokens[1]) chdir(getenv("HOME"));
            else chdir(tokens[1]);
            continue;
        } else if (strcmp(tokens[0], "exit") == 0) return 0;

        infile = NULL;
        outfile = NULL;
        int numCmds = 1;
        char **cmds[16];
        cmds[0] = tokens;

        for (int i = 0; i < count; i++) {
            if (strcmp(tokens[i], "|") == 0) {
                tokens[i] = NULL;
                cmds[numCmds++] = &tokens[i + 1];//make a new element in cmd that starts at the next token
            } else if (strcmp(tokens[i], "<") == 0) {
                infile = tokens[i+1];
                tokens[i] = NULL;
            } else if (strcmp(tokens[i], ">") == 0) {
                outfile = tokens[i+1];
                tokens[i] = NULL;
            }
        }

        int pipefds[2 * (16 - 1)]; //a large array that holds the pairs of fd's for the pipes
        for (int i = 0; i < numCmds - 1; i++) {
            pipe(pipefds + i * 2);
        }

        for (int i = 0; i < numCmds; i++) {
            pid = fork();
            if (pid == 0) {

                if (i > 0) {// for everything except the first cmd, redirect the input
                    close(0);
                    dup(pipefds[(i - 1) * 2]);
                } else if (infile) {//unless there's a input redirect
                    int fd_in = open(infile, O_RDONLY);
                    close(0);
                    dup(fd_in);
                    close(fd_in);
                }

                if (i < numCmds - 1) {// for everything except the last one redirect the output
                    close(1);
                    dup(pipefds[i * 2 + 1]);
                } else if (outfile) { //unless theres an outpute redirect
                    int fd_out = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    close(1);
                    dup(fd_out);
                    close(fd_out);
                }

                for (int j = 0; j < 2 * (numCmds - 1); j++) close(pipefds[j]);

                execvp(cmds[i][0], cmds[i]);
                perror("execvp");
                exit(1);
            }
        }

        for (int j = 0; j < 2 * (numCmds - 1); j++) close(pipefds[j]);
        for (int i = 0; i < numCmds; i++) wait(NULL);

        for (int i = 0; tokens[i] != NULL; i++) {
            free(tokens[i]);
        }
    }

    free(tokens);
}
