#include "shell.hpp"

static deque<string> HISTORY;
static const size_t HISTORY_MAX =20;
static string HISTORY_FILE;
static int hind=-1;

static void is_historyfile(){
    if(!HISTORY_FILE.empty()){
        return;
    }
    const char* p=getenv("HOME");
    if(!p){
        struct passwd* pw=getpwuid(getuid());
        p=pw?pw->pw_dir:".";
    }
    HISTORY_FILE =string(p)+"/.shell_history";
}

void loadhisory(){
    is_historyfile();
    HISTORY.clear();
    string l;
    ifstream inside(HISTORY_FILE);
    while(getline(inside,l)){
        if(!l.empty()){
            HISTORY.push_back(l);
            if(HISTORY.size()>HISTORY_MAX){
                HISTORY.pop_front();
            }
        }
    }
    hind=-1;
}

void savehistory(){
    is_historyfile();
    ofstream outside(HISTORY_FILE,std::ios::trunc);
    if(!outside){
        // std::cerr << "HIST_FILE = " << HISTORY_FILE << std::endl;
        perror("Saving History");
        return;
    }
    for(auto &a:HISTORY){
        outside<<a<<"\n";
    }
}

void addhistory(string& s){
    if(s.empty()){
        hind=-1;
        return;
    }
    if(!HISTORY.empty()&& HISTORY.back()==s){
        hind=-1;
        return;
    }
    HISTORY.push_back(s);
    if(HISTORY.size()>HISTORY_MAX){
        HISTORY.pop_front();
    }
    hind=-1;
}

bool prevhistory(string &up){
    if(HISTORY.empty()){
        return false;
    }
    if(hind==0){
        return false;
    }
    if(hind<0){
        hind=(int)HISTORY.size();
    }
    hind--;
    up =HISTORY[(size_t)hind];
    return true;
}

bool nexthistory(string &down){
    if(HISTORY.empty()||hind<0){
        return false;
    }
    if(hind>=(int)HISTORY.size()-1){
        hind=(int)HISTORY.size();
        down.clear();
        return true;
    }
    hind++;
    if(hind==(int)HISTORY.size()){
        down.clear();
    }
    else{
        down=HISTORY[(size_t)hind];
    }
    return true;
}

void printhistory(int n){
    fprintf(stderr, "History file: %s\n", HISTORY_FILE.c_str());
    if(n<=0){
        return;
    }
    int s=(int)HISTORY.size()-n;
    if(s<0){
        s=0;
    }
    for(size_t i=(size_t)s;i<HISTORY.size();i++){
        ssize_t x=write(STDOUT_FILENO,HISTORY[i].c_str(),HISTORY[i].size());
        if(x<0){
            perror("write");
        }
        ssize_t y=write(STDOUT_FILENO,"\n",1);
        if(y<0){
            perror("write");
        }
    }
}

int build_history(const vector<string>arg,int outfd){
    int n=10;
    if(arg.size()>1){
        n=atoi(arg[1].c_str());
        if(n<=0){
            n=10;
        }
        if(n>20){
            n=20;
        }
    }
    int r=-1;
    if(outfd!=STDOUT_FILENO){
        r=dup(STDOUT_FILENO);
        if(r==-1){perror("Dup");}
        dup2(outfd,STDOUT_FILENO);
    }
    printhistory(n);
    if(r!=-1){
        dup2(r,STDOUT_FILENO);
        close(r);
    }
    return 0;
}