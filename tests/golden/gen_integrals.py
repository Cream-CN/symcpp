#!/usr/bin/env python3
import os
from sympy import symbols, integrate, sstr, exp, log, sympify
HERE=os.path.dirname(os.path.abspath(__file__)); OUT=os.path.join(HERE,"golden_integrals.tsv")
x=symbols("x")
cases=["3*x**2+2*x+1","x**4","x","5","1/(1+x)","1/(2*x+3)","1/x","exp(x)","exp(2*x+1)","log(1+x)","x*exp(x)","2*x*exp(3*x)","7*x**3-4*x+2","1/(2*x+5)","exp(3*x-2)","log(2*x+1)","x**2+x+1","-3*x**2+2"]
rows=[]
for p in cases:
    r=integrate(sympify(p),x)
    rows.append("\t".join([p,sstr(r)]))
with open(OUT,"w",encoding="utf-8") as f:
    f.write("# expr\tsstr\n"); f.write("\n".join(rows)+"\n")
print("wrote",OUT,len(rows))
