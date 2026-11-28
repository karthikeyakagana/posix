#include "shell.hpp"

static struct termios o_terminos;

static void disable(){
    tcsetattr(STDIN_FILENO,TCSAFLUSH,&o_terminos);
}

static void enable(){
    tcgetattr(STDIN_FILENO,&o_terminos);
    atexit(disable);
    struct termios org=o_terminos;
    org.c_lflag &= static_cast<tcflag_t>(~(ECHO|ICANON|IEXTEN));
    org.c_iflag &= static_cast<tcflag_t>(~(IXON|ICRNL));
    org.c_oflag |=(OPOST);
    tcsetattr(STDIN_FILENO,TCSAFLUSH,&org);
}

static void clearl(){
    // string c="\r"+string(p.size()+s.size(),' ')+"\r";
    static const char seq[]="\r\x1b[2K\r";
    ssize_t x=write(STDOUT_FILENO,seq,sizeof(seq)-1);
    if(x<0){
        perror("write");
    }
    // write(STDOUT_FILENO,c.c_str(),c.size());
}

//direcory autocomplete
static vector<string>dir_match(const string& p){
    vector<string>result;
    string dir = ".";
    string base = p;
    size_t sl = p.rfind('/');
    if (sl!=string::npos) {
        dir=p.substr(0,sl);
        if (dir.empty()) 
            dir = "/";
        base = p.substr(sl+1);
    }
    if (DIR* d=opendir(dir.c_str())) {
        while (dirent* de=readdir(d)) {
            string n=de->d_name;
            if (n.rfind(base,0)==0) {
                string prefix=(sl==string::npos) ? "" : p.substr(0,sl+1);
                result.push_back(prefix+n);
            }
        }
        closedir(d);
    }
    return result;
}

static vector<string>cmd_match(const string& p){
    vector<string>result;
    const char* built[]={"cd","pwd","echo","ls","pinfo","history","search",nullptr};
    for(int i=0;built[i];i++){
        string c=built[i];
        if(c.rfind(p,0)==0){
            result.push_back(c);
        }
    }
    const char* ep=getenv("PATH");
    if(!ep){
        return result;
    }
    set<string> seen(result.begin(),result.end());
    string path=ep;
    size_t start=0;
    while (true) {
        size_t co=path.find(':',start);
        string directory =(co==string::npos) ?path.substr(start) :path.substr(start, co - start);
        if (directory.empty()) directory = "."; 
        if (DIR* d = opendir(directory.c_str())) {
            while (dirent* de = readdir(d)) {
                string n = de->d_name;
                if (n.rfind(p, 0) == 0) {
                    string full = directory + "/" + n;
                    if (access(full.c_str(), X_OK) == 0 && !seen.count(n)) {
                        seen.insert(n);
                        result.push_back(n);
                    }
                }
            }
            closedir(d);
        }
        if (co == string::npos) break;
        start = co + 1;
    }
    return result;
}

static string common(const vector<string>& s){
    if(s.empty()){
        return "";
    }
    string p=s[0];
    for(size_t i=0;i<s.size();i++){
        size_t j=0;
        while(j<p.size()&& j<s[i].size() && p[j]==s[i][j]){
            j++;
        }
        p.resize(j);
    }
    return p;
}

string readcmdline(){
    string prompt_d=prompt();
    ssize_t x=write(STDOUT_FILENO,prompt_d.c_str(),prompt_d.size());
    if(x<0){
        perror("write");
    }
    enable();
    string b;
    size_t ind=0; //Insertion Index
    while(true){
        char c;
        ssize_t n=read(STDIN_FILENO,&c,1);
        if(n<=0){
            disable();
            return "";
        }
        //enter
        if(c=='\r'||c=='\n'){
            ssize_t y=write(STDOUT_FILENO,"\n",1);
            if(y<0){
                perror("write");
            }
            disable();
            return b;
        }
        //backspace
        else if((unsigned char)c==127 ||c=='\b'){
            if(ind>0){
                b.erase(b.begin()+(int)ind-1);
                ind--;
                clearl();
                ssize_t y=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                if(y<0){
                    perror("write");
                }
                size_t m=b.size()-ind;
                while(m--){
                    ssize_t z=write(STDOUT_FILENO,"\b",1);
                    if(z<0){
                        perror("write");
                    }
                }
            }
        }
        //autocomplete
        else if(c=='\t'){
            //last token
            size_t s=b.find_last_of(" \t");
            if(s==string::npos){
                s=0;
            }
            else{
                s+=1;
            }
            vector<string>match;
            string p=b.substr(s,ind-s);
            bool ftoken=(s==0);
            //dir or cmd?
            if(ftoken){
                match=cmd_match(p);
            }
            else {
                match=dir_match(p);
            }
            //beeping
            if(match.empty()){
                ssize_t y=write(STDOUT_FILENO,"\a",1);
                if(y<0){
                    perror("write");
                }
            }
            //autocomplete
            else if(match.size()==1){
                string m1=match[0];
                b.replace(s,ind-s,m1);
                ind=s+m1.size();
                clearl();
                ssize_t y=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                if(y<0){
                    perror("write");
                }
            }
            else{
                string lp=common(match);
                if(lp.size()>p.size()){
                    b.replace(s,ind-s,lp);
                    ind=s+lp.size();
                    clearl();
                    ssize_t y=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                    if(y<0){
                        perror("write");
                    }
                }
                else{
                    ssize_t y=write(STDOUT_FILENO,"\n",1);
                    if(y<0){
                        perror("write");
                    }
                    for(auto&a:match){
                        ssize_t h=write(STDOUT_FILENO,a.c_str(),a.size());
                        if(h<0){
                            perror("write");
                        }
                        ssize_t l=write(STDOUT_FILENO," ",2);
                        if(l<0){
                            perror("write");
                        }
                    }
                    ssize_t z=write(STDOUT_FILENO,"\n",1);
                    if(z<0){
                        perror("write");
                    }
                    ssize_t l=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                    if(l<0){
                        perror("write");
                    }
                }

            }
        }
        // cntrl D
        else if(c==4){
            ssize_t y=write(STDOUT_FILENO,"\n",1);
            if(y<0){
                perror("write");
            }
            disable();
            runn=false;
            return "";
        }
        //Escape seq
        else if(c=='\x1b'){
            char ses[2];
            if(read(STDIN_FILENO,&ses[0],1)<=0)
                continue;
            if(read(STDIN_FILENO,&ses[1],1)<=0)
                continue;
            if(ses[0]=='['){
                //Up arrow - prev command
                if(ses[1]=='A'){
                    string h;
                    if(prevhistory(h)){
                        b=h;
                        ind=b.size();
                        clearl();
                        ssize_t y=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                        if(y<0){
                            perror("write");
                        }
                    }
                    else{
                        ssize_t y=write(STDOUT_FILENO,"\a",1);
                        if(y<0){
                            perror("write");
                        }
                    }
                }
                //Down arrow - next command
                else if(ses[1]=='B'){
                    string h;
                    if(nexthistory(h)){
                        b=h;
                        ind=b.size();
                        clearl();
                        ssize_t y=write(STDOUT_FILENO,(prompt_d+b).c_str(),prompt_d.size()+b.size());
                        if(y<0){
                            perror("write");
                        }
                    }
                }
                //right arrow - move cursor to the right
                else if(ses[1]=='C'){
                    if(ind<b.size()){
                        ssize_t y=write(STDOUT_FILENO,&b[ind],1);
                        if(y<0){
                            perror("write");
                        }
                        ind++;
                    }
                    else{
                        ssize_t y=write(STDOUT_FILENO,"\a",1);
                        if(y<0){
                            perror("write");
                        }
                    }
                }
                //left arrow - move cursor to the left
                else if(ses[1]=='D'){
                    if(ind>0){
                        ssize_t y=write(STDOUT_FILENO,"\b",1);
                        if(y<0){
                            perror("write");
                        }
                        ind--;
                    }
                    else{
                        ssize_t y=write(STDOUT_FILENO,"\a",1);
                        if(y<0){
                            perror("write");
                        }
                    }
                }
            }
        }
        else{
            b.insert(b.begin()+(int)ind,c);
            ind++;
            ssize_t y=write(STDOUT_FILENO,&c,1);
            if(y<0){
                perror("write");
            }
            if(ind<b.size()){
                string t=b.substr(ind);
                ssize_t l=write(STDOUT_FILENO,t.c_str(),t.size());
                if(l<0){
                    perror("write");
                }
                for(size_t i=0;i<t.size();i++){
                    ssize_t h=write(STDOUT_FILENO,"\b",1);
                    if(h<0){
                        perror("write");
                    }
                }
            }
        }
    }

}