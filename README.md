# Compiler Pascal to ASM
Le projet est basé sur ce déput framagit que j'ai cloné puis étendu.
https://framagit.org/jourlin/cericompiler

A simple compiler.
From : Pascal-like imperative LL(k) langage
To : 64 bit 80x86 assembly langage (AT&T)

## Exemples de code pascal :
```pascal
CASE 3>5 OF 
    TRUE : DISPLAY 1==1;
    FALSE : DISPLAY 1==2
    END.
```
```pascal
BEGIN 
    DISPLAY 'B';
    DISPLAY 'o';
    DISPLAY 'n';
    DISPLAY 'j';
    DISPLAY 'o';
    DISPLAY 'u';
    DISPLAY 'r';
    DISPLAY '\n';
END.
```
```pascal
VAR
    a : INTEGER.
FOR a:=11 DOWNTO a==0 STEP 2 DO
    BEGIN
        DISPLAY a;
        DISPLAY '\n';
    END.
```
```pascal
IF 2.5>=2.6 THEN
    DISPLAY 1==1
ELSE
    DISPLAY 1==2.
```
```pascal
VAR
    a : INTEGER.
a:=1;
WHILE a<10 DO
    IF a==1 THEN
        BEGIN
            a:=9;
            DISPLAY a;
            DISPLAY '\n'
        END
    ELSE 
        BEGIN
            a:=10;
            DISPLAY a;
            DISPLAY '\n'
        END.
```
```pascal
VAR
    a,b : DOUBLE.
a:=2.2;
b:=6.4;
DISPLAY a+b;
DISPLAY '\n'.
```