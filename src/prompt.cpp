#include "shell.hpp"

string homedir;
string prevdir;
pid_t f_pid = -1;  // no foreground child is running
bool runn = true;

static string username(){
    struct passwd* p = getpwuid(getuid());
    return p ? string(p->pw_name) : "user";
}

static string hostname() {
    char hname[256];
    hname[0]=0;
    if(gethostname(hname,sizeof(hname))==-1) return "host";
    return string(hname);
}

string tpath(const string& p) {
    if(p.rfind(homedir,0)==0) {
        if(p==homedir) {
            return "~";
        }
        if(homedir.size()>1 && p.size()>homedir.size() && p[homedir.size()]=='/'){
            return "~"+p.substr(homedir.size());
        }
    }
    return p;
}

string prompt() {
    char cwd[4096];
    if(!getcwd(cwd,sizeof(cwd))) {
        strcpy(cwd,"?");
    }
    string s="<"+username()+"@"+hostname()+":"+tpath(cwd)+">";
    const char* b="\x1b[34m";
    const char* r="\x1b[37m";
    return string(b)+s+string(r);
}