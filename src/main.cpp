#include "shell.hpp"

int main() {
    char cwd[4096];
    getcwd(cwd, sizeof(cwd));
    homedir=cwd;
    prevdir.clear();
    singalhandle();
    loadhisory();

    while(runn){
        string c =readcmdline();
        string r=c;
        if(!runn) {
            break;
        }
        trimming(c);
        if(c.empty()){
            continue;
        }
        addhistory(r);
        savehistory();
        auto command=split_semicolons(c);
        for(auto&cm: command) {
            Pipe p=parse_pipe(cm);
            if(!p.seg.empty()&& !p.seg[0].arg.empty() && p.seg[0].arg[0]=="exit") {
                runn=false;
                break;
            }
            run_pipeline(p);
        }

    }
    return 0;
}