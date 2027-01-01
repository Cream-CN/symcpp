#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/integrals/integrals.hpp"
#include "symcpp/simplify/simplify.hpp"
using namespace symcpp;
static std::vector<std::string> st(const std::string& l){std::vector<std::string> o;std::size_t s=0;while(true){std::size_t p=l.find('\t',s);if(p==std::string::npos){o.push_back(l.substr(s));break;}o.push_back(l.substr(s,p-s));s=p+1;}return o;}
int main(int argc,char**argv){if(argc!=2)return 2;std::ifstream in(argv[1]);int t=0,f=0,ln=0;std::string line;while(std::getline(in,line)){++ln;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()||line[0]=='#')continue;auto a=st(line);if(a.size()!=2)return 1;++t;try{ExprPtr got=integrate(parsing::parse_expr(a[0]),Symbol::make("x"));ExprPtr want=parsing::parse_expr(a[1]);ExprPtr d=simplify(sub(got,want));if(!eq(d,zero())){++f;if(f<=20)std::cerr<<"FAIL "<<ln<<" "<<a[0]<<" got ["<<printing::sstr(got)<<"] want ["<<a[1]<<"] diff ["<<printing::sstr(d)<<"]\n";}}catch(const std::exception&e){++f;if(f<=20)std::cerr<<"FAIL ex "<<ln<<" "<<a[0]<<" "<<e.what()<<"\n";}}std::cout<<argv[1]<<": "<<(t-f)<<"/"<<t<<" passed\n";return f?1:0;}
