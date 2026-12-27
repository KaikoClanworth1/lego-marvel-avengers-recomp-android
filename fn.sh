#!/bin/bash
# fn.sh <rva hex>: print a recompiled function
awk -v n="void f_$1(Ctx&C){" 'index($0,n)==1{p=1} p{print substr($0,1,190)} p&&/^}/{exit}' build/gen/g*.cpp
