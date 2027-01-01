#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/series/limits.hpp"
using namespace symcpp;
static std::vector<std::string> st(const std::string& l){std::vector<std::string> o;std::size_t s=0;while(true){std::size_t p=l.find('\t',s);if(p==std::string::npos){o.push_back(l.substr(s));break;}o.push_back(l.substr(s,p-s));s=p+1;}return o;}
int main(int argc,char**argv){if(argc!=2)return 2;std::ifstream in(argv[1]);int t=0,f=0,ln=0;std::string line;while(std::getline(in,line)){++ln;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()||line[0]=='#')continue;auto a=st(line);if(a.size()!=3)return 1;++t;try{ExprPtr r=limit(parsing::parse_expr(a[0]),Symbol::make("x"),parsing::parse_expr(a[1]));std::string g=printing::sstr(r);if(g!=a[2]){++f;if(f<=20)std::cerr<<"FAIL "<<ln<<" "<<a[0]<<" @"<<a[1]<<" got ["<<g<<"] want ["<<a[2]<<"]\n";}}catch(const std::exception&e){++f;if(f<=20)std::cerr<<"FAIL ex "<<ln<<" "<<a[0]<<" "<<e.what()<<"\n";}}std::cout<<argv[1]<<": "<<(t-f)<<"/"<<t<<" passed\n";return f?1:0;}
