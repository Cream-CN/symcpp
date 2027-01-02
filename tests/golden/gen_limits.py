#!/usr/bin/env python3
import os
from sympy import symbols, limit, sstr, exp, log, Rational
HERE=os.path.dirname(os.path.abspath(__file__)); OUT=os.path.join(HERE,"golden_limits.tsv")
x=symbols("x")
cases=[("2*x+3",1),("(x**2-1)/(x-1)",1),("(x**3-1)/(x**2-1)",1),("(x**2-4)/(x-2)",2),
       ("(3*x**2-2*x+1)",2),("1/(1+x)",0),("exp(x)",0),("exp(x)",1),("log(1+x)",0),("log(1+x)",1),
       ("x**2/(x+1)",1),("(x**3+2*x)/(x+1)",2),("1/(1-x)",2),("(x**2+3*x+1)/(x+2)",3),("(x**4-1)/(x-1)",1),
       ("(2*x**3-x)/(x**2+1)",1),("(x-1)/(x+1)",3),("exp(2*x)",0),("log(2*x+1)",1),("(x**2-2*x+1)/(x-1)",1)]
rows=[]
for e,pt in cases:
    r=limit(__import__('sympy').sympify(e),x,pt)
    rows.append("\t".join([e,str(pt),sstr(r)]))
with open(OUT,"w",encoding="utf-8") as f:
    f.write("# expr\tpoint\tsstr\n"); f.write("\n".join(rows)+"\n")
print("wrote",OUT,len(rows))
