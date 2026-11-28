#include "shell.hpp"

int build_pinfo(const vector<string>&args,int outfd){
    pid_t pid=getpid();
    int n=(int)args.size();
    if(n>1){
        pid=(pid_t)atoi(args[1].c_str());
    }
    string sp="/proc/"+to_string(pid)+"/stat"; // /proc/pid/stat
    ifstream in(sp);
    if(!in){
        perror("pinfo h");
        return 1;
    }
    string t;
    vector<string>s;
    string c;
    getline(in,c);
    size_t start=c.find('(');
    size_t end=c.rfind(')');
    string one=c.substr(0,start-1);
    string sec=c.substr(start+1,end-start-1);

    s.push_back(one);
    s.push_back(sec);

    string rest=c.substr(end+2);
    istringstream iss(rest);
    while(iss>>t){
        s.push_back(t);
    }
    if(s.size()<23){
        fprintf(stderr,"pinfo: parse error\n");
        return 1;
    }

    char ps=s[2][0]; // process state

    string spm="/proc/"+to_string(pid)+"/statm"; // /proc/pid/statm
    ifstream in2(spm);
    long m =0;
    if(in2){
        in2>>m;
    }
    char epath[4096];
    string spe="/proc/"+to_string(pid)+"/exe";
    ssize_t pl=readlink(spe.c_str(),epath,sizeof(epath)-1);
    if(pl!=-1){
        epath[pl]=0;
    }
    else{
        epath[0]=0;
    }

    ostringstream op;
    op<<"Process Status -- {"<<ps;
    if(pid==f_pid){
        op<<"+";
    }
    op<<"}\n"<<"memory -- "<<m<<"\n";

    string cepath=epath;
    if(cepath.rfind(homedir,0)==0){
        cepath="~"+cepath.substr(homedir.size());
    }
    op<<"Executable Path -- "<<cepath<<"\n";

    string res=op.str();
    int r=-1;
    if(outfd!=STDOUT_FILENO){
        r=dup(STDOUT_FILENO);
        dup2(outfd,STDOUT_FILENO);
    }
    ssize_t x=write(STDOUT_FILENO,res.c_str(),res.size());
    if(x<0){
        perror("write");
    }
    //cout<<res;
    if(r!=-1){
        dup2(r,STDOUT_FILENO);
        close(r);
    }
    return 0;
}