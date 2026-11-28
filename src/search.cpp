#include "shell.hpp"

static bool helpsearch(const string& bdir, const string& req){
    DIR* d=opendir(bdir.c_str());
    if(!d){
        return false;
    }
    struct dirent* ent;
    while((ent=readdir(d))){
        string n=ent->d_name;
        if(n=="."||n==".."){
            continue;
        }
        if(n==req){
            closedir(d);
            return true;
        }
        string nxt=bdir+"/"+n;
        struct stat st{};
        if(lstat(nxt.c_str(),&st)==0 && S_ISDIR(st.st_mode)){
            if(helpsearch(nxt,req)){
                closedir(d);
                return true;
            }
        }
    }
    closedir(d);
    return false;
}

int build_search(const vector<string>&args,int outfd){
    if(args.size()!=2){
        fprintf(stderr,"Usage: search <name>\n");
        return 1;
    }
    char cd[4096];
    if(getcwd(cd,sizeof(cd))==NULL) {
        perror("getcwd");
        return 1;
    }
    bool ans=helpsearch(cd,args[1]);
    string fans=ans?"True\n":"False\n";

    int r=-1;
    if(outfd!=STDOUT_FILENO){
        r=dup(STDOUT_FILENO);
        dup2(outfd,STDOUT_FILENO);
    }
    ssize_t x=write(STDOUT_FILENO,fans.c_str(),fans.size());
    if(x<0){
        perror("write");
    }
    if(r!=-1){
        dup2(r,STDOUT_FILENO);
        close(r);
    }
    return 0;
}
