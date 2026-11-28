#include "shell.hpp"

//when child finish
void childhandler(int){
    int status;
    pid_t pid;
    while((pid=waitpid(-1,&status,WNOHANG))>0){
        string message ="Background process "+to_string(pid)+" exited\n";
        //write(STDOUT_FILENO,message.c_str(),message.size());
    }
}

//ctrl c
void inthandler(int){
    if(f_pid>0){
        kill(f_pid,SIGINT);
        static const char seq[]="\r\x1b[2K\r";
        write(STDOUT_FILENO,seq,sizeof(seq)-1);
    }
}

//ctrl z
void stphandler(int){
    if(f_pid>0){
        kill(f_pid,SIGTSTP);
        static const char seq[]="\r\x1b[2K\r";
        write(STDOUT_FILENO,seq,sizeof(seq)-1);
    }
}

void singalhandle(){
    struct sigaction sa{};
    sa.sa_handler=childhandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags=SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD,&sa,nullptr);
    signal(SIGINT,inthandler);
    signal(SIGTSTP,stphandler);
}