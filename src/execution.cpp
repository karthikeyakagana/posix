#include "shell.hpp"
static int launch_seg(cmdseg &s,int inpfd,int outfd,bool /*ilast*/,bool bckgrnd){
    if(s.s_is_build){
        return run_built(s,inpfd,outfd);
    }

    pid_t pid=fork();
    if(pid<0){
        perror("fork");
        return 1;
    }
//child
    if(pid==0){
        if(bckgrnd){
            setpgid(0,0);
        }
        if(inpfd!= STDIN_FILENO){
            if(dup2(inpfd,STDIN_FILENO)<0){
                perror("dup2 pipe in"); 
                _exit(1); 
            }
        }
        if(outfd!=STDOUT_FILENO){
            if(dup2(outfd,STDOUT_FILENO)<0){ 
                perror("dup2 pipe out"); 
                _exit(1); 
            }
        }
        if(inpfd!= STDIN_FILENO)  
            close(inpfd);
        if(outfd!=STDOUT_FILENO) 
            close(outfd);
        if(!s.r.in.empty()){
            int fd=openinputfile(s.r.in);
            if(fd==-1){ _exit(1); }
            if(dup2(fd,STDIN_FILENO)<0){ 
                perror("dup2 <"); 
                _exit(1); 
            }
            close(fd);
        }
        if(!s.r.out_o.empty()){
            int fd = open(s.r.out_o.c_str(), O_WRONLY|O_CREAT|O_TRUNC, 0666);
            if(fd==-1){ 
                perror("open >"); 
                _exit(1); 
            }
            if(dup2(fd,STDOUT_FILENO)<0){ 
                perror("dup2 >"); 
                _exit(1);
            }
            close(fd);
        }
        if(!s.r.out_a.empty()){
            int fd = open(s.r.out_a.c_str(), O_WRONLY|O_CREAT|O_APPEND, 0666);
            if(fd==-1){
                perror("open >>");
                _exit(1);
            }
            if(dup2(fd,STDOUT_FILENO)<0){
                perror("dup2 >>");
                _exit(1); 
            }
            close(fd);
        }
        vector<char*> argv;
        argv.reserve(s.arg.size()+1);
        for(auto& t : s.arg) argv.push_back(const_cast<char*>(t.c_str()));
        argv.push_back(nullptr);

        execvp(argv[0], argv.data());
        perror("execvp");
        _exit(127);
    }
    //parent
    else{
        if(bckgrnd){
            string m="["+to_string(pid)+"]\n";
            ssize_t x=write(STDOUT_FILENO,m.c_str(),m.size());
            if(x<0){
                perror("write");
            }
            return 0;
        }else{
            f_pid=pid;
            int status=0;
            while(true){
                pid_t r = waitpid(pid,&status,WUNTRACED);
                if(r==-1){
                    if(errno==EINTR) continue;
                    perror("waitpid");
                    break;
                }
                if(WIFEXITED(status)||WIFSIGNALED(status)||WIFSTOPPED(status))
                    break;
            }
            f_pid=-1;
            if(WIFSTOPPED(status)){}
            return WIFEXITED(status);
        }
    }
    return 0;
}


int run_pipeline(Pipe p){
    size_t n=p.seg.size();
    int inpfd=STDIN_FILENO;
    int lstatus=0;
    for(size_t i=0;i<n;i++){
        int pfd[2]={-1,-1};
        int outfd=STDOUT_FILENO;
        bool ilast=(i==n-1);
        if(!ilast){
            if(pipe(pfd)==-1){
                perror("pipe");
                return 1;
            }
            outfd=pfd[1];
        }

        lstatus=launch_seg(p.seg[i],inpfd,outfd,ilast,p.bgrnd);
        if(outfd!=STDOUT_FILENO){
            close(outfd);
        }
        if(!ilast){
            if(inpfd!=STDIN_FILENO)
                close(inpfd);
            inpfd=pfd[0];
        }
    }
    if(inpfd!=STDIN_FILENO)
        close(inpfd);
    return lstatus;
}