#include "shell.hpp"

// remove leading and trailing zeros
void trimming(string& s){
    size_t i=0;
    while(i<s.size() && isspace((unsigned char)s[i])) 
        i++;
    size_t j=s.size();
    while(i<j && isspace((unsigned char)s[j-1]))
        j--;
    s = s.substr(i,j-i);
}

// is path a directory
bool ispathdir(string &p) {
    struct stat st;
    return stat(p.c_str(),&st) ==0 && S_ISDIR(st.st_mode);
}

// open input filr in read only mode
int openinputfile(const string& p) {
    int fd = open(p.c_str(),O_RDONLY);
    if(fd==-1)
        perror("open failed");
    return fd;
}

// open output file either appending or tuncate
int openoutputfile(const string &p, bool a) {
    int fd = open(p.c_str(), O_WRONLY | O_CREAT| (a ? O_APPEND : O_TRUNC),0644);
    if (fd ==-1)
        perror("open failed");
    return fd;
}

// make mode bits into string
string permission_string(mode_t p) {
    string a;
    a += S_ISDIR(p) ? 'd' : S_ISLNK(p) ? 'l' :'-';
    a += (S_IRUSR & p) ? 'r':'-';
    a += (S_IWUSR & p) ? 'w':'-';
    a += (S_IXUSR & p) ? 'x':'-';
    a += (S_IRGRP & p) ? 'r':'-';
    a += (S_IWGRP & p) ? 'w':'-';
    a += (S_IXGRP & p) ? 'x':'-';
    a += (S_IROTH & p) ? 'r':'-';
    a += (S_IWOTH & p) ? 'w':'-';
    a += (S_IXOTH & p) ? 'x':'-';
    return a;
}

