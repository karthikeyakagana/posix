#include "shell.hpp"

static inline size_t splspace(const string& s, size_t t){
    auto d=[&](size_t k)->unsigned char{return (unsigned char)s[k];};

    unsigned char c=d(t);
    if(c<=0x7F) {
        return (c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f') ? 1:0;
    }
    if(t+1<s.size()&& c==0xC2 && d(t+1)==0xA0)
        return 2;
    if (t+2<s.size() && c==0xE2 && d(t+1)==0x80) {
        unsigned char q = d(t+2);
        if (q >= 0x80 && q <= 0x8B) 
            return 3; 
        if (q == 0xAF) 
            return 3;
    }
    if (t+2<s.size()&&c==0xE1 && d(t+1)==0x9A && d(t+2)==0x80) 
        return 3;
    if (t+2<s.size()&&c==0xE3&& d(t+1)==0x80 && d(t+2)==0x80) 
        return 3;
    return 0;
}

vector<string> tokenise(const string &str) {
    vector<string>ans;
    string curr;
    auto flush = [&](){
        if(!curr.empty()){ ans.push_back(curr); curr.clear(); }
    };
    int n=str.size();
    for(int i=0;i<n;i++) {
        char c=str[i];
        //isspace((unsigned char)c)
        if(size_t k=splspace(str,i)) {
            flush();
            i+=k-1;
            continue;
        }
        if(c=='<'||c=='>'|| c=='|' || c=='&' || c==';'){
            flush();
            if(c=='>'&& i+1<n && str[i+1]=='>'){
                ans.push_back(">>");
                i++;
            }
            else{
                ans.push_back(string(1,c));
            }
            continue;
        }
        curr.push_back(c);
    }
    flush();
    return ans;
}


vector<string> split_semicolons(const string& str) {
    vector<string> ans;
    string curr;
    int n=str.size();
    for(int i=0;i<n;i++) {
        char c=str[i];
        if(c==';') {
            trimming(curr);
            if(!curr.empty()){
                ans.push_back(curr);
            }
            curr.clear();
        }
        else{
            curr.push_back(c);
        }
    }
    trimming(curr);
    if(!curr.empty()){
        ans.push_back(curr);
    }
    return ans;
}

static void redirections(cmdseg& s){
    vector<string>out;
    int n=s.arg.size();
    for(int i=0;i<n;i++){
        string t=s.arg[i];
        if(t=="<"|| t==">" || t==">>"){
            if(i+1>=n){
                fprintf(stderr,"Missing file for redirection\n");
                break;
            }
            string f=s.arg[i+1];
            if(t=="<"){
                s.r.in =f;
            }
            else if(t==">"){
                s.r.out_o=f;
            }
            else{
                s.r.out_a=f;
            }
            i++;
        }
        else{
            out.push_back(t);
        }
    }
    s.arg.swap(out);
}

Pipe parse_pipe(const string& str){
    Pipe p;
    string s=str;
    trimming(s);
    if(!s.empty() && s.back()=='&'){
        p.bgrnd=true;
        s.pop_back();
        trimming(s);
    }
    stringstream ss(s);
    string part;
    vector<string>segments;
    string curr;
    int n=s.size();
    for(int i=0;i<n;i++) {
        char c=s[i];
        if(c=='|') {
            trimming(curr);
            if(!curr.empty()){
                segments.push_back(curr);
            }
            curr.clear();
        }
        else{
            curr.push_back(c);
        }
    }
    trimming(curr);
    if(!curr.empty()){
        segments.push_back(curr);
    }
    for(auto& a:segments){
        cmdseg seg;
        seg.arg=tokenise(a);
//         for(size_t i=0;i<seg.arg.size();++i){
//     fprintf(stderr, "tok[%zu]=`%s`\n", i, seg.arg[i].c_str());
// }
        redirections(seg);
        seg.s_is_build=!seg.arg.empty() && is_built(seg.arg[0]);
        p.seg.push_back(move(seg));
    }
    return p;
}