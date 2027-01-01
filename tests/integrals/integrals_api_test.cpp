#include <iostream>
#include <string>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/integrals/integrals.hpp"
#include "symcpp/simplify/simplify.hpp"
using namespace symcpp;
namespace { int c=0,f=0; void ck(bool b,const std::string&w){++c;if(!b){++f;std::cerr<<"FAIL: "<<w<<"\n";}} ExprPtr P(const std::string&s){return parsing::parse_expr(s);} ExprPtr X(){return Symbol::make("x");}
void eqint(const std::string& e,const std::string& want,const std::string&w){try{ExprPtr d=simplify(sub(integrate(P(e),X()),P(want)));ck(eq(d,zero()),w);}catch(const std::exception&ex){ck(false,w+": "+ex.what());}}
bool throws_int(const std::string&e){try{integrate(P(e),X());}catch(const IntegralError&){return true;}catch(...){}return false;}
void run(){
 eqint("3*x**2+2*x+1","x**3+x**2+x","poly"); eqint("x**4","x**5/5","monomial");
 eqint("5","5*x","constant"); eqint("1/(1+x)","log(1+x)","linear reciprocal");
 eqint("1/(2*x+3)","log(2*x+3)/2","scaled linear reciprocal"); eqint("1/x","log(x)","pole linear");
 eqint("exp(x)","exp(x)","exp"); eqint("exp(2*x+1)","exp(2*x+1)/2","scaled exp");
 eqint("log(1+x)","x*log(1+x)-x+log(1+x)","log linear"); eqint("x*exp(x)","(x-1)*exp(x)","x exp x");
 eqint("2*x*exp(3*x)","(6*x-2)*exp(3*x)/9","x exp 3x"); eqint("-3*x**2+2","-x**3+2*x","negative coeff");
 ck(printing::sstr(integrate_rational(P("3*x**2+1/(x+1)"),X())) == "x**3 + log(x + 1)" || eq(simplify(sub(integrate_rational(P("3*x**2+1/(x+1)"),X()), P("x**3+log(1+x)"))),zero()), "rational entry point");
 ck(eq(simplify(sub(integrate_definite(P("3*x**2"),X(),Integer::make(0),Integer::make(1)),one())),zero()), "definite integral 0..1");
 ck(eq(simplify(sub(integrate_definite(P("exp(x)"),X(),Integer::make(0),Integer::make(1)), sub(P("E"),one()))),zero()), "definite exp integral");
 ck(throws_int("x**2/(1+x)"),"unsupported rational function");
 ck(throws_int("x*x**x"),"unsupported product");
 try{integrate(P("x"),Integer::make(1));ck(false,"non-symbol");}catch(const IntegralError&){ck(true,"non-symbol");}
 try{integrate_definite(P("x"),X(),Integer::make(0),P("E"));ck(false,"non-rational bound");}catch(const IntegralError&){ck(true,"non-rational bound");}
 auto throws_def = [](const std::string& e, const std::string& a, const std::string& b){ try{integrate_definite(P(e),X(),P(a),P(b));}catch(const IntegralError&){return true;}catch(...){} return false; };
 ck(throws_def("1/x","-1","1"), "definite 1/x across pole");
 ck(throws_def("1/x","0","1"), "definite 1/x endpoint pole");
 ck(throws_def("1/x**2","-1","1"), "definite 1/x^2 across pole");
 ck(throws_def("1/(x-1)","0","2"), "definite rational crossing pole");
 ck(throws_def("log(x)","0","1"), "definite log endpoint singularity");
 ck(eq(simplify(sub(integrate_definite(P("1/x**2"),X(),Integer::make(-2),Integer::make(-1)),P("1/2"))),zero()), "definite 1/x^2 away from pole");
 { ExprPtr n1=add(Integer::make_str("100000000000000000000"),one());
   ck(eq(integrate(P("x**100000000000000000000"), X()), div(pow(X(), n1), n1)), "huge exponent exact power-rule integral");
   ck(eq(integrate(P("(x+1)**100000000000000000000"), X()), div(pow(add(X(),one()), n1), n1)), "huge linear power exact integral"); }
}}
int main(){run();std::cout<<"integrals_api: "<<(c-f)<<"/"<<c<<" checks passed\n";return f?1:0;}
