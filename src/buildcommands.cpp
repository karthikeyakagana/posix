#include "shell.hpp"

static string pad_left(const string& s,size_t w){
    size_t n=s.size();
    if(n>=w) 
        return s;
    return string(w-n, ' ')+s;
}
static string pad_right(const string& s,size_t w){
    size_t n=s.size();
    if(n>=w) 
        return s;
    return s+string(w-n,' ');
}
static string basename_only(const string& s){
    if(s.empty()) 
        return s;
    size_t end=s.size();
    while(end>0 && s[end-1]=='/') 
        end--;
    if(end==0) 
        return "/";
    size_t pos=s.rfind('/', end-1);
    if(pos==string::npos) 
        return s.substr(0, end);
    return s.substr(pos+1, end-(pos+1));
}

bool is_built(const string& c){
    static set<string>commands={"cd","pwd","echo","ls","pinfo","history","search"};
    return commands.count(c);
}

int build_cd(const vector<string>&args){
    string req;
    if(args.size()>2) {
        fprintf(stderr,"Invalid arguments\n");
        return 1;
    }
    if(args.size()==1 || args[1]=="~") {
        req=homedir;
    }
    else if(args[1]=="-") {
        if(prevdir.empty()) {
            fprintf(stderr,"cd: Old working directory not set");
            return 1;
        }
        req=prevdir;
        ssize_t x = write(STDOUT_FILENO,(req+"\n").c_str(),req.size()+1);
        if(x<0) {
            perror("write");
        }
    }
    else if(args[1]==".") {
        return 0;
    }
    else if(args[1]=="..") {
        req="..";
    }
    else {
        req=args[1];
        if(req[0]=='~' && !req.empty()) {
            req=homedir+req.substr(1);
        }
    }
    char c[4096];
    if(!getcwd(c,sizeof(c))) {
        perror("getcwd failed");
        return 1;
    }
    bool home = (string(c)==homedir);
    bool parent = (args.size()>1 && args[1]=="..");

    if(chdir(req.c_str())==-1) {
        perror("cd");
        return 1;
    }

    if(home && parent) {
        char n[4096];
        if(getcwd(n,sizeof(n))) {
            string f = string(n)+"\n";
            //write(STDOUT_FILENO,f.c_str(),f.size());
        }
    }
    prevdir=c;
    return 0;
}

int build_pwd(vector<string>&, int outfd) {
    char req[4096];
    if(!getcwd(req,sizeof(req))) {
        perror("pwd");
        return 1;
    }
    string a = string(req)+"\n";
    int currstd=-1;
    if(outfd!=STDOUT_FILENO){
        currstd = dup(STDOUT_FILENO);
        if(currstd==-1) {
            perror("dup");
            return 1;
        }
        if(dup2(outfd,STDOUT_FILENO)==-1){
            perror("dup2");
            close(currstd);
            return 1;
        }
    }
    ssize_t x = write(STDOUT_FILENO,a.c_str(),a.size());
    if(x<0){
        perror("write");
    }
    if(outfd!=STDOUT_FILENO) {
        dup2(currstd,STDOUT_FILENO);
        close(currstd);
    }
    return 0;
}

int build_echo(vector<string>&args, int outfd) {
    string res;
    if(args.size()>1) {
        for(size_t i=1;i<args.size();i++) {
            if(i>1){
                res+=' ';
            }
            res+=args[i];
        }
    }
    res+='\n';
    int currstd=-1;
    if(outfd!=STDOUT_FILENO){
        currstd = dup(STDOUT_FILENO);
        if(currstd==-1) {
            perror("dup");
            return 1;
        }
        if(dup2(outfd,STDOUT_FILENO)==-1){
            perror("dup2");
            close(currstd);
            return 1;
        }
    }
    ssize_t x = write(STDOUT_FILENO,res.c_str(),res.size());
    if(x<0){
        perror("write");
    }
    if(outfd!=STDOUT_FILENO) {
        dup2(currstd,STDOUT_FILENO);
        close(currstd);
    }
    return 0;
}

static string datentime(time_t t){
    char dnt[64];
    tm* tnd =localtime(&t);
    strftime(dnt,sizeof(dnt),"%b %e %H:%M",tnd);
    return dnt;
}

bool lists(const string& p, bool a_flag, bool l_flag, vector<string>&out) {
    DIR* d=opendir(p.c_str());
    if(!d){
        perror("ls");
        return false;
    }
    vector<string>allnames;
    struct dirent* directory;
    while((directory=readdir(d))){
        string name=directory->d_name;
        if(!a_flag && name[0]=='.') 
            continue;
        allnames.push_back(name);
    }
    closedir(d);
    sort(allnames.begin(),allnames.end());

    if(!l_flag){
        for(auto& n:allnames) {
            out.push_back(n);
        }
        return true;
    }
    struct Item {
        string name,nlink,user,group,size,perms,date,linkto;
        mode_t mode;
        bool islnk;
    };
    vector<Item> items;
    size_t w_links=0,w_user=0,w_group=0,w_size=0;

    for(auto& name:allnames){
        string cp = p + (p=="/"?"":"/")+name;
        struct stat st{};
        if(lstat(cp.c_str(), &st)==-1){
            perror("ls");
            continue;
        }
        Item it;
        it.name=name;
        it.perms=permission_string(st.st_mode);
        it.nlink=to_string((long long)st.st_nlink);
        struct passwd* us=getpwuid(st.st_uid);
        struct group* grp=getgrgid(st.st_gid);
        it.user=us?us->pw_name:to_string((long long)st.st_uid);
        it.group=grp?grp->gr_name:to_string((long long)st.st_gid);
        it.size=to_string((long long)st.st_size);
        it.date=datentime(st.st_mtime);
        it.mode=st.st_mode;
        it.islnk=S_ISLNK(st.st_mode);
        if(it.islnk){
            char t[4096];
            ssize_t n=readlink(cp.c_str(),t,sizeof(t)-1);
            if(n!=-1){
                t[n]='\0';
                it.linkto=t;
            }
        }
        if(it.nlink.size()>w_links) 
            w_links=it.nlink.size();
        if(it.user.size()>w_user)   
            w_user=it.user.size();
        if(it.group.size()>w_group) 
            w_group=it.group.size();
        if(it.size.size()>w_size)   
            w_size=it.size.size();
        items.push_back(it);
    }

    for(size_t i=0;i<items.size();i++){
        Item& it=items[i];
        string l;
        l+=it.perms;
        l+=" ";
        l+=pad_left(it.nlink,w_links);
        l+=" ";
        l+=pad_right(it.user,w_user);
        l+=" ";
        l+=pad_right(it.group,w_group);
        l+=" ";
        l+=pad_left(it.size,w_size);
        l+=" ";
        l+=it.date;
        l+=" ";
        l+=it.name;
        if(it.islnk && !it.linkto.empty()){
            l+=" -> ";
            l+=it.linkto;
        }
        out.push_back(l);
    }
    return true;
}

int build_ls(const vector<string>&args,int outfd) {
    bool a_flag=false;
    bool l_flag=false;
    vector<string>path,output;
    string s;
    for(size_t i=1;i<args.size();i++) {
        s=args[i];
        if(s=="-a"){
            a_flag=true;
        }
        else if(s=="-l"){
            l_flag=true;
        }
        else if(s=="-al" || s=="-la"){
            a_flag=true;
            l_flag=true;
        }
        else if(s==".." || s=="." || s=="~" || !s.empty()){
            if(s=="~"){
                s=homedir;
            }
            path.push_back(s);
        }
    }
    if(path.empty()) {
        path.push_back(".");
    }
    string p;
    for(size_t i=0;i<path.size();i++){
        p=path[i];
        if(p=="~") {
            p=homedir;
        }
        if(path.size()>1) {
            output.push_back(p+":");
        }
        if(ispathdir(p)) {
            vector<string>out;
            if(lists(p,a_flag,l_flag,out)) {
                for(auto& l:out){
                    output.push_back(l);
                }
            }
        }
        else {
            struct stat st;
            if(lstat(p.c_str(),&st)==-1) {
                perror("ls");
                continue;
            }
            if(l_flag) {
                string l=permission_string(st.st_mode);
                string nlink=to_string((long long)st.st_nlink);
                struct passwd* us= getpwuid(st.st_uid);
                struct group* grp= getgrgid(st.st_gid);
                string user=us?us->pw_name:to_string((long long)st.st_uid);
                string group=grp?grp->gr_name:to_string((long long)st.st_gid);
                string size=to_string((long long)st.st_size);
                string date=datentime(st.st_mtime);
                string name=basename_only(p);
                size_t w_links=nlink.size();
                size_t w_user=user.size();
                size_t w_group=group.size();
                size_t w_size=size.size();
                l+=" ";
                l+=pad_left(nlink,w_links); 
                l+=" ";
                l+=pad_right(user,w_user ); 
                l+=" ";
                l+=pad_right(group,w_group); 
                l+=" ";
                l+=pad_left(size,w_size );  
                l+=" ";
                l+=date; 
                l+=" ";
                l+=name;
                if(S_ISLNK(st.st_mode)) {
                    char t[4096];
                    ssize_t n=readlink(p.c_str(),t,sizeof(t)-1);
                    if(n!=-1){
                        t[n]='\0';
                        l += " -> ";
                        l+=t;
                    }
                }
                output.push_back(l);
            }
            else {
                output.push_back(basename_only(p));
            }
        }
        if(i+1<path.size()) {
            output.push_back("");
        }
    }
    int currstd=-1;
    if(outfd!=STDOUT_FILENO){
        currstd = dup(STDOUT_FILENO);
        if(currstd==-1) {
            perror("dup");
            return 1;
        }
        if(dup2(outfd,STDOUT_FILENO)==-1){
            perror("dup2");
            close(currstd);
            return 1;
        }
    }
    for(auto& line:output) {
        ssize_t x = write(STDOUT_FILENO,line.c_str(),line.size());
        if(x<0){
            perror("write");
        }
        ssize_t y = write(STDOUT_FILENO,"\n",1);
        if(y<0){
            perror("write");
        }
    }
    if(outfd!=STDOUT_FILENO) {
        dup2(currstd,STDOUT_FILENO);
        close(currstd);
    } 
    return 0;
}

int run_built(cmdseg& s,int inpfd,int outfd){
    int sin=-1;
    int sout=-1;
    // Input Redirection
    if(!s.r.in.empty()){
        int fd=openinputfile(s.r.in);
        if(fd==-1) return 1;
        sin=dup(STDIN_FILENO);
        dup2(fd,STDIN_FILENO);
        close(fd);
    }
    else if(inpfd!=STDIN_FILENO){
        sin=dup(STDIN_FILENO);
        dup2(inpfd,STDIN_FILENO);
    }
    //Output redirection
    if(!s.r.out_a.empty()||!s.r.out_o.empty()){
        int fd=openoutputfile(!s.r.out_o.empty()?s.r.out_o:s.r.out_a,!s.r.out_o.empty()?false:true);
        if(fd==-1) return 1;
        sout=dup(STDOUT_FILENO);
        dup2(fd,STDOUT_FILENO);
        close(fd);
    }
    else if(outfd!=STDOUT_FILENO){
        sout=dup(STDOUT_FILENO);
        dup2(outfd,STDOUT_FILENO);
    }

    int r=0;
    string command=s.arg[0];
    if(command=="cd"){
        r=build_cd(s.arg);
    }
    else if(command=="pwd"){
        r=build_pwd(s.arg,STDOUT_FILENO);
    }
    else if(command=="echo"){
        r=build_echo(s.arg,STDOUT_FILENO);
    }
    else if(command=="ls"){
        r=build_ls(s.arg,STDOUT_FILENO);
    }
    else if(command=="pinfo"){
        r=build_pinfo(s.arg,STDOUT_FILENO);
    }
    else if(command=="history"){
        r=build_history(s.arg,STDOUT_FILENO);
    }
    else if(command=="search"){
        r=build_search(s.arg,STDOUT_FILENO);
    }
    else {
        r=1;
    }
    if(sin!=-1){
        dup2(sin,STDIN_FILENO);
        close(sin);
    }
    if(sout!=-1){
        dup2(sout,STDOUT_FILENO);
        close(sout);
    }
    return r;

}