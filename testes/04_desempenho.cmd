# Teste de desempenho em 32 MB - Normal vs Huge Pages
init 33554432

alloc 940000 first
alloc 960000 best
alloc 980000 worst
alloc 1000000 next
alloc 1020000 first
alloc 1040000 best
alloc 940000 worst
alloc 960000 next
alloc 980000 first
alloc 1000000 best
alloc 1020000 worst
alloc 1040000 next
alloc 940000 first
alloc 960000 best
alloc 980000 worst
alloc 1000000 next
alloc 1020000 first
alloc 1040000 best
alloc 940000 worst
alloc 960000 next
alloc 980000 first
alloc 1000000 best
alloc 1020000 worst
alloc 1040000 next
alloc 940000 first
alloc 960000 best
alloc 980000 worst
alloc 1000000 next
alloc 1020000 first
alloc 1040000 best

acessar 6000000
freeid 1
freeid 6
freeid 11
freeid 16
freeid 21
freeid 26
alloc 750000 first
alloc 750000 best
alloc 750000 worst
alloc 750000 next
defrag opt
alloc 980000 first
alloc 980000 best

acessar 6000000
freeid 2
freeid 7
freeid 12
freeid 17
freeid 22
freeid 27
alloc 750000 best
alloc 750000 worst
alloc 750000 next
alloc 750000 first
defrag opt
alloc 980000 worst
alloc 980000 next

acessar 6000000
freeid 3
freeid 8
freeid 13
freeid 18
freeid 23
freeid 28
alloc 750000 worst
alloc 750000 next
alloc 750000 first
alloc 750000 best
defrag opt
alloc 980000 first
alloc 980000 best

acessar 6000000
freeid 4
freeid 9
freeid 14
freeid 19
freeid 24
freeid 29
alloc 750000 next
alloc 750000 first
alloc 750000 best
alloc 750000 worst
defrag opt
alloc 980000 worst
alloc 980000 next

stats
