#include <iostream>
#include <string>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/series/limits.hpp"
using namespace symcpp;
namespace { int c=0,f=0; void ck(bool b,const std::string&w){++c;if(!b){++f;std::cerr<<"FAIL: "<<w<<"\n";}} ExprPtr P(const std::string&s){return parsing::parse_expr(s);} ExprPtr X(){return Symbol::make("x");}
bool throws_lim(const std::string&e,const std::string&p){try{limit(P(e),X(),P(p));}catch(const LimitError&){return true;}catch(...){}return false;}
void run(){
 ck(printing::sstr(limit(P("2*x+3"),X(),Integer::make(1)))=="5","poly");
 ck(printing::sstr(limit(P("(x**2-1)/(x-1)"),X(),Integer::make(1)))=="2","cancellation");
 ck(printing::sstr(limit(P("(x**3-1)/(x**2-1)"),X(),Integer::make(1)))=="3/2","double cancellation");
 ck(printing::sstr(limit(P("(x**2-4)/(x-2)"),X(),Integer::make(2)))=="4","value at 2");
 ck(printing::sstr(limit(P("exp(x)"),X(),Integer::make(1)))=="E","exp limit");
 ck(printing::sstr(limit(P("log(1+x)"),X(),Integer::make(1)))=="log(2)","log limit");
 ck(printing::sstr(limit_left(P("2*x+3"),X(),Integer::make(1)))=="5","left limit");
 ck(printing::sstr(limit_right(P("2*x+3"),X(),Integer::make(1)))=="5","right limit");
 ck(printing::sstr(limit(P("(x**2-2*x+1)/(x-1)"),X(),Integer::make(1)))=="0","zero numerator cancellation");
 ck(throws_lim("1/x","0"),"divergent reciprocal");
 ck(throws_lim("x/(x-1)","1"),"divergent rational");
 ck(throws_lim("exp(x)","x"),"non-rational point");
 ck(throws_lim("log(x)","0"),"log zero boundary");
 ck(throws_lim("exp(1/x)","0"),"exp infinite argument boundary");
 ck(throws_lim("exp(-1/x**2)","0"),"exp negative infinite argument boundary");
 ck(throws_lim("(1+x)**(1/x)","0"),"indeterminate power boundary");
 ck(throws_lim("x**x","0"),"zero power zero indeterminate boundary");
 ck(throws_lim("x**y","0"),"unevaluated zero base power boundary");
 ck(printing::sstr(limit(P("log(1+x)/x"),X(),Integer::make(0)))=="1","log over x L'Hopital");
 ck(printing::sstr(limit(P("(exp(x)-1)/x"),X(),Integer::make(0)))=="1","exp minus one over x L'Hopital");
 try{limit(P("x"),Integer::make(1),Integer::make(0));ck(false,"non-symbol");}catch(const LimitError&){ck(true,"non-symbol");}
}}
int main(){run();std::cout<<"limits_api: "<<(c-f)<<"/"<<c<<" checks passed\n";return f?1:0;}
