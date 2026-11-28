#pragma once
#include<bits/stdc++.h>
#include<unistd.h>
#include<sys/types.h>
#include<sys/stat.h>
#include<sys/wait.h>
#include<fcntl.h>
#include<pwd.h>
#include<grp.h>
#include<dirent.h>
#include<signal.h>
#include<termios.h>
#include<errno.h>
#include<ctime>
#include<string>

using namespace std;

// Constants
extern bool runn;
extern string homedir;
extern string prevdir;
extern pid_t f_pid;


struct redir{
    string in, out_o, out_a; // <,>,>>
};
struct cmdseg{
    vector<string> arg;
    redir r;
    bool s_is_build=false;
};
struct Pipe{
    vector<cmdseg>seg;
    bool bgrnd=false;
};

vector<string> tokenise(const string &str);
vector<string> split_semicolons(const string& str);
Pipe parse_pipe(const string& str);


void loadhisory();
void savehistory();
void addhistory(string& s);
bool prevhistory(string &up);
bool nexthistory(string &down);
void printhistory(int n=10);


// prompt
string prompt();
string tpath(const string& p);  // converts path into display

string readcmdline();

bool is_built(const string&c);
int run_built(cmdseg& s,int infd=STDIN_FILENO, int outfd=STDOUT_FILENO);

int build_cd(const vector<string>&args);
int build_pwd(const vector<string>&args, int outfd);
int build_echo(const vector<string>&args,int outfd);
int build_ls(const vector<string>&args,int outfd);
int build_pinfo(const vector<string>&args,int outfd);
int build_search(const vector<string>&args,int outfd);
int build_history(const vector<string>arg,int outfd);

string permission_string(mode_t p);
void trimming(string& s);
int openinputfile(const string& p);
int openoutputfile(const string &p, bool a);
bool ispathdir(string &p);

int run_pipeline(Pipe p);

void singalhandle();
void childhandler();
void inthandler();
void stphandler();