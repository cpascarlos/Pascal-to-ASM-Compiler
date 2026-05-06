//  A compiler from a very simple Pascal-like structured language LL(k)
//  to 64-bit 80x86 Assembly langage
//  Copyright (C) 2019 Pierre Jourlin
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//  
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//  
//  You should have received a copy of the GNU General Public License
//  along with this program.  If not, see <https://www.gnu.org/licenses/>.

// Build with "make compilateur"


#include <string>
#include <iostream>
#include <cstdlib>
#include <set>
#include <map>
#include <FlexLexer.h>
#include "tokeniser.h"
#include <cstring>

using namespace std;

enum OPREL {EQU, DIFF, INF, SUP, INFE, SUPE, WTFR};
enum OPADD {ADD, SUB, OR, WTFA};
enum OPMUL {MUL, DIV, MOD, AND ,WTFM};
enum TYPE  {UNSIGNED_INT, BOOL, UNKNOWN_TYPE, CHAR, DOUBLE};

TOKEN current;				// Current token


FlexLexer* lexer = new yyFlexLexer; // This is the flex tokeniser
// tokens can be read using lexer->yylex()
// lexer->yylex() returns the type of the lexicon entry (see enum TOKEN in tokeniser.h)
// and lexer->YYText() returns the lexicon entry as a string

	
map<string, enum TYPE> DeclaredVariables;
unsigned long long TagNumber=0;

bool IsDeclared(const char *id){
	return DeclaredVariables.find(id)!=DeclaredVariables.end();
}


void Error(string s){
	cerr << "Ligne n°"<<lexer->lineno()<<", lu : '"<<lexer->YYText()<<"'("<<current<<"), mais ";
	cerr<< s << endl;
	exit(-1);
}

// Program := [DeclarationPart] StatementPart
// DeclarationPart := "[" Letter {"," Letter} "]"
// StatementPart := Statement {";" Statement} "."
// Statement := AssignementStatement
// AssignementStatement := Letter "=" Expression

// Expression := SimpleExpression [RelationalOperator SimpleExpression]
// SimpleExpression := Term {AdditiveOperator Term}
// Term := Factor {MultiplicativeOperator Factor}
// Factor := Number | Letter | "(" Expression ")"| "!" Factor
// Number := Digit{Digit}

// AdditiveOperator := "+" | "-" | "||"
// MultiplicativeOperator := "*" | "/" | "%" | "&&"
// RelationalOperator := "==" | "!=" | "<" | ">" | "<=" | ">="  
// Digit := "0"|"1"|"2"|"3"|"4"|"5"|"6"|"7"|"8"|"9"
// Letter := "a"|...|"z"
	
		
TYPE Identifier(void){
	TYPE type;
	if(!IsDeclared(lexer->YYText())){
		Error(string("Erreur : Variable '") + lexer->YYText() + "' non déclarée");
	}
	type=DeclaredVariables[lexer->YYText()];
	cout << "\tpush "<<lexer->YYText()<<endl;
	current=(TOKEN) lexer->yylex();
	return type;
}

TYPE Number(void){
	double d;					// 64-bit float
	unsigned int *i;			// pointer to a 32 bit unsigned int 
	string	number=lexer->YYText();
	if(number.find(".")!=string::npos){
		// Floating point constant number
		d=atof(lexer->YYText());
		i=(unsigned int *) &d; // i points to the const double
		//cout <<"\tpush $"<<*i<<"\t# Conversion of "<<d<<endl;
		// Is equivalent to : 
		cout <<"\tsubq $8,%rsp\t\t\t# allocate 8 bytes on stack's top"<<endl;
		cout <<"\tmovl	$"<<*i<<", (%rsp)\t# Conversion of "<<d<<" (32 bit high part)"<<endl;
		cout <<"\tmovl	$"<<*(i+1)<<", 4(%rsp)\t# Conversion of "<<d<<" (32 bit low part)"<<endl;
		current=(TOKEN) lexer->yylex();
		return DOUBLE;
	}
	else{ // Integer Constant
		cout <<"\tpush $"<<atoi(lexer->YYText())<<endl;
		current=(TOKEN) lexer->yylex();
		return UNSIGNED_INT;
	}
	
}

TYPE CharConst(void){
	cout<<"\tmovq $0, %rax"<<endl;
	cout<<"\tmovb $"<<lexer->YYText()<<",%al"<<endl;
	cout<<"\tpush %rax\t# push a 64-bit version of "<<lexer->YYText()<<endl;
	current=(TOKEN) lexer->yylex();
	return CHAR;
}

TYPE Expression(void);			// Called by Term() and calls Term()

TYPE Factor(void){
	TYPE type;
	if (current == RPARENT) {
		current = (TOKEN) lexer->yylex();
		type = Expression();
		if (current != LPARENT)
			Error("')' était attendu");  // ")" expected
		else
			current = (TOKEN) lexer->yylex();
	}
	else if (current == NUMBER) {
		type = Number();
	}
	else if (current == ID) {
		type = Identifier();
	}
	else if (current == CHARCONST) {
		type = CharConst();
	}
	else {
		Error("'(', ou constante ou variable attendue.");
	}

	return type;
}

// MultiplicativeOperator := "*" | "/" | "%" | "&&"
OPMUL MultiplicativeOperator(void){
	OPMUL opmul;
	if(strcmp(lexer->YYText(),"*")==0)
		opmul=MUL;
	else if(strcmp(lexer->YYText(),"/")==0)
		opmul=DIV;
	else if(strcmp(lexer->YYText(),"%")==0)
		opmul=MOD;
	else if(strcmp(lexer->YYText(),"&&")==0)
		opmul=AND;
	else opmul=WTFM;
	current=(TOKEN) lexer->yylex();
	return opmul;
}

// Term := Factor {MultiplicativeOperator Factor}
TYPE Term(void){
	OPMUL mulop;
	TYPE TermType1,TermType2;
	TermType1 = Factor();
	while(current==MULOP){
		mulop=MultiplicativeOperator();		// Save operator in local variable
		TermType2 = Factor();
		if(TermType1!=TermType2)
		{
			Error("Les 2 opérandes ne sont pas du même type.");
		}
		switch(mulop){
			case AND:
				if(TermType2!=BOOL)
					Error("type non booléen pour l'opérateur AND");
				cout << "\tpop %rbx"<<endl;	// get first operand
				cout << "\tpop %rax"<<endl;	// get second operand
				cout << "\tmulq	%rbx"<<endl;	// a * b -> %rdx:%rax
				cout << "\tpush %rax\t# AND"<<endl;	// store result
				break;
			case MUL:
				if(TermType2!=UNSIGNED_INT&&TermType2!=DOUBLE)
					Error("type non numérique pour la multiplication");
				if(TermType2==UNSIGNED_INT){
					cout << "\tpop %rbx"<<endl;	// get first operand
					cout << "\tpop %rax"<<endl;	// get second operand
					cout << "\tmulq	%rbx"<<endl;	// a * b -> %rdx:%rax
					cout << "\tpush %rax\t# MUL"<<endl;	// store result
				}
				else{
					cout<<"\tfldl	8(%rsp)\t"<<endl;
					cout<<"\tfldl	(%rsp)\t# first operand -> %st(0) ; second operand -> %st(1)"<<endl;
					cout<<"\tfmulp	%st(0),%st(1)\t# %st(0) <- op1 + op2 ; %st(1)=null"<<endl;
					cout<<"\tfstpl 8(%rsp)"<<endl;
					cout<<"\taddq	$8, %rsp\t# result on stack's top"<<endl; 
				}
				break;
			case DIV:
				if(TermType2!=UNSIGNED_INT&&TermType2!=DOUBLE)
					Error("type non numérique pour la division");
				if(TermType2==UNSIGNED_INT){
					cout << "\tpop %rbx"<<endl;	// get first operand
					cout << "\tpop %rax"<<endl;	// get second operand
					cout << "\tmovq $0, %rdx"<<endl; 	// Higher part of numerator  
					cout << "\tdiv %rbx"<<endl;			// quotient goes to %rax
					cout << "\tpush %rax\t# DIV"<<endl;		// store result
				}
				else{
					cout<<"\tfldl	(%rsp)\t"<<endl;
					cout<<"\tfldl	8(%rsp)\t# first operand -> %st(0) ; second operand -> %st(1)"<<endl;
					cout<<"\tfdivp	%st(0),%st(1)\t# %st(0) <- op1 + op2 ; %st(1)=null"<<endl;
					cout<<"\tfstpl 8(%rsp)"<<endl;
					cout<<"\taddq	$8, %rsp\t# result on stack's top"<<endl; 
				}
				break;
			case MOD:
				if(TermType2!=UNSIGNED_INT)
					Error("type non entier pour le modulo");
				cout << "\tmovq $0, %rdx"<<endl; 	// Higher part of numerator  
				cout << "\tdiv %rbx"<<endl;			// remainder goes to %rdx
				cout << "\tpush %rdx\t# MOD"<<endl;		// store result
				break;
			default:
				Error("opérateur multiplicatif attendu");
		}
	}
	return TermType1;
}

// AdditiveOperator := "+" | "-" | "||"
OPADD AdditiveOperator(void){
	OPADD opadd;
	if(strcmp(lexer->YYText(),"+")==0)
		opadd=ADD;
	else if(strcmp(lexer->YYText(),"-")==0)
		opadd=SUB;
	else if(strcmp(lexer->YYText(),"||")==0)
		opadd=OR;
	else opadd=WTFA;
	current=(TOKEN) lexer->yylex();
	return opadd;
}

// SimpleExpression := Term {AdditiveOperator Term}
TYPE SimpleExpression(void){
	OPADD adop;
	TYPE TermType1,TermType2;
	TermType1=Term();
	while(current==ADDOP){
		adop=AdditiveOperator();		// Save operator in local variable
		TermType2=Term();
		if(TermType1!=TermType2)
		{
			Error("Les 2 opérandes ne sont pas du même type.");
		};
		switch(adop){
			case OR:
				if(TermType2!=BOOL)
					Error("opérande non booléenne pour l'opérateur OR");
				cout << "\tpop %rbx"<<endl;	// get first operand
				cout << "\tpop %rax"<<endl;	// get second operand
				cout << "\torq	%rbx, %rax\t# OR"<<endl;// operand1 OR operand2
				cout << "\tpush %rax"<<endl;			// store result
				break;			
			case ADD:
				if(TermType2!=UNSIGNED_INT&&TermType2!=DOUBLE)
					Error("opérande non numérique pour l'addition");
				if(TermType2==UNSIGNED_INT){
					cout << "\tpop %rbx"<<endl;	// get first operand
					cout << "\tpop %rax"<<endl;	// get second operand
					cout << "\taddq	%rbx, %rax\t# ADD"<<endl;	// add both operands
					cout << "\tpush %rax"<<endl;			// store result
				}
				else{
					cout<<"\tfldl	8(%rsp)\t"<<endl;
					cout<<"\tfldl	(%rsp)\t# first operand -> %st(0) ; second operand -> %st(1)"<<endl;
					cout<<"\tfaddp	%st(0),%st(1)\t# %st(0) <- op1 + op2 ; %st(1)=null"<<endl;
					cout<<"\tfstpl 8(%rsp)"<<endl;
					cout<<"\taddq	$8, %rsp\t# result on stack's top"<<endl; 
				}
				break;			
			case SUB:	
				if(TermType2!=UNSIGNED_INT&&TermType2!=DOUBLE)
					Error("opérande non numérique pour la soustraction");
				if(TermType2==UNSIGNED_INT){
					cout << "\tpop %rbx"<<endl;	// get first operand
					cout << "\tpop %rax"<<endl;	// get second operand
					cout << "\tsubq	%rbx, %rax\t# ADD"<<endl;	// add both operands
					cout << "\tpush %rax"<<endl;			// store result
				}
				else{
					cout<<"\tfldl	(%rsp)\t"<<endl;
					cout<<"\tfldl	8(%rsp)\t# first operand -> %st(0) ; second operand -> %st(1)"<<endl;
					cout<<"\tfsubp	%st(0),%st(1)\t# %st(0) <- op1 - op2 ; %st(1)=null"<<endl;
					cout<<"\tfstpl 8(%rsp)"<<endl;
					cout<<"\taddq	$8, %rsp\t# result on stack's top"<<endl; 
				}
				break;	
			default:
				Error("opérateur additif inconnu");
		}
	}
	return TermType1;
}

// VarDeclaration := Ident {"," Ident} ":" Type
void VarDeclaration(void)
{
	TYPE type;
	set<string> idents;

	if(current!=ID)
		Error("Un identificater était attendu");
	idents.insert(lexer->YYText());
	current=(TOKEN) lexer->yylex();
	while(current==COMMA){
		current=(TOKEN) lexer->yylex();
		if(current!=ID)
			Error("Un identificateur était attendu");
		idents.insert(lexer->YYText());
		current=(TOKEN) lexer->yylex();
	}
	if(current!=COLON)
		Error("caractère ':' attendu");
	current=(TOKEN) lexer->yylex();
	if(strcmp(lexer->YYText(),"BOOLEAN")==0)
	{
		current=(TOKEN) lexer->yylex();
		type=BOOL;
	}
	else if(strcmp(lexer->YYText(),"INTEGER")==0)
	{
		current=(TOKEN) lexer->yylex();
		type=UNSIGNED_INT;
	}
	else if(strcmp(lexer->YYText(),"CHAR")==0)
	{
		current=(TOKEN) lexer->yylex();
		type=CHAR;
	}
	else if(strcmp(lexer->YYText(),"DOUBLE")==0)
	{
		current=(TOKEN) lexer->yylex();
		type=DOUBLE;
	}
	else	
		Error("type attendu");

	for (set<string>::iterator it=idents.begin(); it!=idents.end(); ++it){
	    switch(type){
			case BOOL:
			case UNSIGNED_INT:
				cout << *it << ":\t.quad 0"<<endl;
				break;
			case DOUBLE:
				cout << *it << ":\t.double 0.0"<<endl;
				break;
			case CHAR:
				cout << *it << ":\t.byte 0"<<endl;
				break;
			default:
				Error("type inconnu.");
		};
		DeclaredVariables[*it]=type;
	}
}


// VarDeclarationPart := "VAR" VarDeclaration {";" VarDeclaration} "."
void VarDeclarationPart(void)
{
	current=(TOKEN) lexer->yylex();
	VarDeclaration();
	while(current==SEMICOLON){
		current=(TOKEN) lexer->yylex();
		VarDeclaration();
	}
	if(current!=DOT)
		Error("'.' attendu");
	current=(TOKEN) lexer->yylex();
}

// RelationalOperator := "==" | "!=" | "<" | ">" | "<=" | ">="  
OPREL RelationalOperator(void){
	OPREL oprel;
	if(strcmp(lexer->YYText(),"==")==0)
		oprel=EQU;
	else if(strcmp(lexer->YYText(),"!=")==0)
		oprel=DIFF;
	else if(strcmp(lexer->YYText(),"<")==0)
		oprel=INF;
	else if(strcmp(lexer->YYText(),">")==0)
		oprel=SUP;
	else if(strcmp(lexer->YYText(),"<=")==0)
		oprel=INFE;
	else if(strcmp(lexer->YYText(),">=")==0)
		oprel=SUPE;
	else oprel=WTFR;
	current=(TOKEN) lexer->yylex();
	return oprel;
}

// Expression := SimpleExpression [RelationalOperator SimpleExpression]
TYPE Expression(void){
	TYPE termType1, termType2;
	OPREL oprel;
	termType1=SimpleExpression();
	if(current==RELOP){
		oprel=RelationalOperator();
		termType2=SimpleExpression();
		if(termType2!=termType1)
			Error("types incompatibles pour la comparaison");
		if(termType1!=DOUBLE)
		{
			cout << "\tpop %rax"<<endl;
			cout << "\tpop %rbx"<<endl;
			cout << "\tcmpq %rax, %rbx"<<endl;
		}
		else{
			cout<<"\tfldl	(%rsp)\t"<<endl;
			cout<<"\tfldl	8(%rsp)\t# first operand -> %st(0) ; second operand -> %st(1)"<<endl;
			cout<<"\t addq $16, %rsp\t# 2x pop nothing"<<endl;
			cout<<"\tfcomip %st(1)\t\t# compare op1 and op2 -> %RFLAGS and pop"<<endl;
			cout<<"\tfaddp %st(1)\t# pop nothing"<<endl;
		} 
		switch(oprel){
			case EQU:
				cout << "\tje Vrai"<<++TagNumber<<"\t# If equal"<<endl;
				break;
			case DIFF:
				cout << "\tjne Vrai"<<++TagNumber<<"\t# If different"<<endl;
				break;
			case SUPE:
				cout << "\tjae Vrai"<<++TagNumber<<"\t# If above or equal"<<endl;
				break;
			case INFE:
				cout << "\tjbe Vrai"<<++TagNumber<<"\t# If below or equal"<<endl;
				break;
			case INF:
				cout << "\tjb Vrai"<<++TagNumber<<"\t# If below"<<endl;
				break;
			case SUP:
				cout << "\tja Vrai"<<++TagNumber<<"\t# If above"<<endl;
				break;
			default:
				Error("Opérateur de comparaison inconnu");
		}
		cout << "\tpush $0\t\t# False"<<endl;
		cout << "\tjmp Suite"<<TagNumber<<endl;
		cout << "Vrai"<<TagNumber<<":\tpush $0xFFFFFFFFFFFFFFFF\t\t# True"<<endl;	
		cout << "Suite"<<TagNumber<<":"<<endl;
		return BOOL;
	}
	return termType1;
}


// AssignementStatement := Identifier ":=" Expression
void AssignementStatement(void){
	TYPE type1, type2;
	string variable;
	if(current!=ID)
		Error("Identificateur attendu");
	if(!IsDeclared(lexer->YYText())){
		cerr << "Erreur : Variable '"<<lexer->YYText()<<"' non déclarée"<<endl;
		exit(-1);
	}
	variable=lexer->YYText();
	type1=DeclaredVariables[variable];
	current=(TOKEN) lexer->yylex();
	if(current!=ASSIGN)
		Error("caractères ':=' attendus");
	current=(TOKEN) lexer->yylex();
	type2=Expression();
	if(type2!=type1){
		cerr<<"Type variable "<<type1<<endl;
		cerr<<"Type Expression "<<type2<<endl;
		Error("types incompatibles dans l'affectation");
	}
	if(type1==CHAR){
		cout << "\tpop %rax"<<endl;
		cout << "\tmovb %al,"<<variable<<endl;
	}
	else
		cout << "\tpop "<<variable<<endl;
}

void Statement(void);


void DisplayStatement(void){
	enum TYPE type;
	unsigned long long tag=++TagNumber;
	current=(TOKEN) lexer->yylex();
	type=Expression();
	switch(type){
	case UNSIGNED_INT:
		cout << "\tpop %rsi\t# The value to be displayed"<<endl;
		cout << "\tmovq $FormatString1, %rdi\t# \"%llu\\n\""<<endl;
		cout << "\tmovl	$0, %eax"<<endl;
		cout << "\tcall	printf@PLT"<<endl;
		break;
	case BOOL:
			cout << "\tpop %rdx\t# Zero : False, non-zero : true"<<endl;
			cout << "\tcmpq $0, %rdx"<<endl;
			cout << "\tje False"<<tag<<endl;
			cout << "\tmovq $TrueString, %rdi\t# \"TRUE\\n\""<<endl;
			cout << "\tjmp Next"<<tag<<endl;
			cout << "False"<<tag<<":"<<endl;
			cout << "\tmovq $FalseString, %rdi\t# \"FALSE\\n\""<<endl;
			cout << "Next"<<tag<<":"<<endl;
			cout << "\tcall	puts@PLT"<<endl;
			break;
	case DOUBLE:
			cout << "\tmovsd	(%rsp), %xmm0\t\t# &stack top -> %xmm0"<<endl;
			cout << "\tsubq	$16, %rsp\t\t# allocation for 3 additional doubles"<<endl;
			cout << "\tmovsd %xmm0, 8(%rsp)"<<endl;
			cout << "\tmovq $FormatString2, %rdi\t# \"%lf\\n\""<<endl;
			cout << "\tmovq	$1, %rax"<<endl;
			cout << "\tcall	printf"<<endl;
			//cout << "nop"<<endl;
			cout << "\taddq $24, %rsp\t\t\t# pop nothing"<<endl;
			break;
	case CHAR:
			cout<<"\tpop %rsi\t\t\t# get character in the 8 lowest bits of %si"<<endl;
			cout << "\tmovq $FormatString3, %rdi\t# \"%c\\n\""<<endl;
			cout << "\tmovl	$0, %eax"<<endl;
			cout << "\tcall	printf@PLT"<<endl;
			break;
	default:
			Error("DISPLAY ne fonctionne pas pour ce type de donnée.");
		}

}

// BlockStatement := "BEGIN" Statement { ";" Statement } "END"
void BlockStatement(void)
{
	if(strcmp(lexer->YYText(),"BEGIN")==0)
	{
		current=(TOKEN) lexer->yylex();
	}
	else 
		Error("BEGIN attendu.");
	Statement();
	while(current==SEMICOLON)
	{
		current=(TOKEN) lexer->yylex();
		Statement();
	}
	if(strcmp(lexer->YYText(),"END")==0)
	{
		current=(TOKEN) lexer->yylex();
	}
	else 
		Error("END attendu.");
}


// WhileStatement := "WHILE" Expression "DO" Statement
void WhileStatement(void)
{
	unsigned long WhileTag=TagNumber;
	TYPE typeexp;
	if(strcmp(lexer->YYText(),"WHILE")==0)
	{
		current=(TOKEN) lexer->yylex();
		WhileTag++;
		TagNumber++;
	}
	else 
		Error("WHILE attendu.");
	cout << "\tjmp Debut"<<WhileTag<<"\t# Premiere iteration de la boucle"<<endl;
	cout << "Debut"<<WhileTag<<": \t\t\t# Début de la boucle"<<endl;
	typeexp = Expression();
	if (typeexp != BOOL)
		Error("Expression non booléenne");
	cout << "\tpop %rax"<<"\t# Je prends le résultat de ma comparaison"<<endl;
	cout << "\tcmpq $0, %rax"<<"\t# 0-0=0 | 0-(tout sauf 0)!=0"<<endl;
	cout << "\tjnz Faire"<<WhileTag<<"\t# If not Zero"<<endl;
	cout << "\tjmp Fin"<<WhileTag<<endl;
	if(strcmp(lexer->YYText(),"DO")==0)
	{
		cout << "Faire"<<WhileTag<<": \t\t\t# True"<<endl;
		current=(TOKEN) lexer->yylex();
		Statement();
	}
	cout << "\tjnz Debut"<<WhileTag<<"\t# On recommence la boucle"<<endl;
	cout << "Fin"<<WhileTag<<":"<<endl;
}


// ForStatement := "FOR" AssignementStatement "TO" Expression "DO" Statement
void ForStatement(void)
{
	unsigned long ForTag=TagNumber;
	bool order = false; // false = TO | true = DOWNTO
	string step = "1";
	TYPE steptype = UNSIGNED_INT;
	if(strcmp(lexer->YYText(),"FOR")==0)
	{
		current=(TOKEN) lexer->yylex();
		ForTag++;
		TagNumber++;
	}
	else 
		Error("FOR attendu.");
	string assignVariable = lexer->YYText();
	AssignementStatement();
	if(strcmp(lexer->YYText(),"TO")==0)
	{
		current=(TOKEN) lexer->yylex();
		order = false;
	}
	else if(strcmp(lexer->YYText(),"DOWNTO")==0)
	{
		current=(TOKEN) lexer->yylex();
		order = true;
	}
	else 
		Error("TO attendu.");
	cout << "\tjmp Debut"<<ForTag<<"\t# Premiere iteration de la boucle"<<endl;
	cout << "Debut"<<ForTag<<": \t\t\t# Début de la boucle"<<endl;
	Expression();
	cout << "\tpop %rax"<<"\t# Je prends le résultat de ma comparaison"<<endl;
	cout << "\tcmpq $0, %rax"<<"\t# 0=0 | 0!=1"<<endl;
	cout << "\tje Faire"<<ForTag<<"\t# If Equal"<<endl;
	cout << "\tjmp Fin"<<ForTag<<endl;
	if(strcmp(lexer->YYText(),"STEP")==0)
	{
		current=(TOKEN) lexer->yylex();
		step = lexer->YYText();
		if(step.find(".")!=string::npos) Error("Le pas doit être un entier.");
		current=(TOKEN) lexer->yylex();
	}
	if(strcmp(lexer->YYText(),"DO")==0)
	{
		cout << "Faire"<<ForTag<<": \t\t\t# True"<<endl;
		current=(TOKEN) lexer->yylex();
		Statement();
	}
	else 
		Error("DO attendu.");
	cout << "\tpush " << assignVariable << endl;
	cout << "\tpop %rax"<<"\t# "<<endl;
	if(steptype==UNSIGNED_INT)
	{
		if(order) 
		{
			cout << "\tcmpq $"<<step<<", %rax"<<endl;
			cout << "\tjb Fin"<<ForTag<<"\t# On termine la boucle si il n'y a pas de quoi faire un pas de plus"<<endl;
			cout << "\tsubq $"<<step<<", %rax" << endl;
		}
		else cout << "\taddq $"<<step<<", %rax" << endl;
		cout << "\tpush %rax" << endl;
		cout << "\tpop " << assignVariable << endl;
	}
	cout << "\tjnz Debut"<<ForTag<<"\t# On recommence la boucle"<<endl;
	cout << "Fin"<<ForTag<<":"<<endl;
}


// IfStatement := "IF" Expression "THEN" Statement [ "ELSE" Statement ]
void IfStatement(void)
{
	int IfTag = ++TagNumber;
	TYPE typeexp;
	if(strcmp(lexer->YYText(),"IF")==0)
	{
		current=(TOKEN) lexer->yylex();
	}
	else 
		Error("IF attendu skuanshsama.");
	typeexp = Expression();
	if (typeexp != BOOL)
		Error("Expression non booléenne");
	cout << "\tpop %rax"<<"\t# Je prends le résultat de ma comparaison"<<endl;
	cout << "\tcmpq $0, %rax"<<"\t# 0-0=0 | 0-(tout sauf 0)!=0"<<endl;
	cout << "\tjnz Vrai"<<IfTag<<"\t# If not Zero"<<endl;
	cout << "\tjmp Suite"<<IfTag<<endl;
	if(strcmp(lexer->YYText(),"THEN")==0)
	{
		current=(TOKEN) lexer->yylex();
		cout << "Vrai"<<IfTag<<": \t\t\t# True"<<endl;
		Statement();
		cout << "\tjmp Fin"<<IfTag<<endl;
	}
	else
		Error("THEN attendu après le IF...");

	if(strcmp(lexer->YYText(),"ELSE")==0)
	{
		cout << "Suite"<<IfTag<<":"<<endl;
		current=(TOKEN) lexer->yylex();
		Statement();
		cout << "\tjmp Fin"<<IfTag<<endl;
	}
	else 
	{
		cout << "Suite"<<IfTag<<": \t\t\t# Pas de ELSE, on passe."<<endl;
		cout << "\tjmp Fin"<<IfTag<<endl;
	}
	cout << "Fin"<<IfTag<<":"<<endl;

}


TYPE Constant()
{
	if(current==NUMBER)
		return Number();
	else
	{
		current = (TOKEN) lexer->yylex();
		return BOOL;
	}
		
}

struct CaseLabel {
	const char* value;
	unsigned long index;
};

CaseLabel caseLabels[100];
int caseLabelCount = 0;

// <case label list> ::= <constant> {, <constant> }
int CaseLabelList(TYPE typeexp, unsigned long index)
{
	while (true)
	{
		const char* valText = strdup(lexer->YYText()); // strdup pour copier la valeur
		TYPE typeconst = Constant();
		if(typeconst != typeexp)
			Error("Les types sont incompatibles pour l'opération.");

		if (caseLabelCount >= 100)
			Error("Trop de labels dans le CASE.");

		caseLabels[caseLabelCount].value = valText;
		caseLabels[caseLabelCount].index = index;
		caseLabelCount++;

		if (current != COMMA)
			break;

		current = (TOKEN) lexer->yylex();
	}
	return 0;
}



// <case list element> ::= <case label list> : <statement> | <empty>
void CaseListElement(TYPE typeexp, unsigned long index, const char* endLabel)
{
	CaseLabelList(typeexp, index);

	if (current != COLON)
		Error("':' attendu après les constantes.");
	current = (TOKEN) lexer->yylex();

	cout << "Cas" << index << ":\n";

	if (current == KEYWORD)
		Statement();
	else
		Error("Statement attendu dans le CASE.");

	cout << "\tjmp " << endLabel << "\n";
}






// <case statement> ::= case <expression> of <case list element> {; <case list element> } end
void CaseStatement(void)
{
	int casecomp = TagNumber;
	TYPE typeexp;
	static char endLabel[64];

	TagNumber++;
	snprintf(endLabel, sizeof(endLabel), "FinCase%lu", TagNumber);  // Remplacé proprement sprintf par snprintf
	unsigned long baseLabel = TagNumber;
	unsigned long labelCount = 0;
	caseLabelCount = 0; // Reset la liste des labels

	// Vérification syntaxique
	if (strcmp(lexer->YYText(), "CASE") == 0)
		current = (TOKEN) lexer->yylex();
	else
		Error("CASE attendu.");

	// Évaluation de l'expression
	typeexp = Expression();
	if (typeexp == UNSIGNED_INT)
		cout << "\tpop %rax\t# Valeur de l'expression à comparer (entier)\n";
	else if (typeexp == DOUBLE)
	{
		cout << "\tfldl (%rsp)\t# Charge le double depuis la pile\n";
		cout << "\tsubq $8, %rsp\t# Espace temporaire pour stockage\n";
		cout << "\tfstpl (%rsp)\t# Sauvegarde le double dans la pile\n";
		cout << "\tpop %rax\t# Récupère le bit pattern du double dans %rax\n";
	}

	if (strcmp(lexer->YYText(), "OF") == 0)
		current = (TOKEN) lexer->yylex();
	else
		Error("OF attendu.");

	// Analyse et enregistrement des blocs
	labelCount++;
	cout << "\njmp CaseComp" << casecomp << "\n";
	CaseListElement(typeexp, baseLabel + labelCount, endLabel);

	while (current == SEMICOLON)
	{
		current = (TOKEN) lexer->yylex();
		labelCount++;
		CaseListElement(typeexp, baseLabel + labelCount, endLabel);
	}

	if (strcmp(lexer->YYText(), "END") == 0)
	{
		current = (TOKEN) lexer->yylex();
	}
	else
		Error("END attendu.");

	// Comparaison centralisée – À placer avant les blocs
	cout << "# Comparaison centralisée\n";
	cout << "CaseComp" << casecomp << ":\n";
	if(typeexp == UNSIGNED_INT)
	{
		for (int i = 0; i < caseLabelCount; ++i)
		{
			cout << "\tcmpq $" << caseLabels[i].value << ", %rax\n";
			cout << "\tje Cas" << caseLabels[i].index << "\n";
		}
	}
	else if(typeexp == DOUBLE)
	{
		cout << "\tsubq $8, %rsp\t# Alloue 8 octets pour %rax\n";
		cout << "\tmovq %rax, (%rsp)\t# Copie %rax (le double à tester) en mémoire\n";
		cout << "\tfldl (%rsp)\t# Charge la valeur à tester dans %st(0)\n";
	
		for (int i = 0; i < caseLabelCount; ++i)
		{
			double d = atof(caseLabels[i].value);
			unsigned int* in = (unsigned int*) &d;
		
			cout << "\n\t# ==== Comparaison avec " << d << " ====\n";
			cout << "\tsubq $8, %rsp\t# Alloue 8 octets pour la constante " << d << "\n";
			cout << "\tmovl $" << in[0] << ", (%rsp)\t# Partie basse (low)\n";
			cout << "\tmovl $" << in[1] << ", 4(%rsp)\t# Partie haute (high)\n";
			cout << "\tfldl (%rsp)\t# Charge la constante dans %st(0)\n";
			cout << "\tfcomip %st(1)\t# Compare constante avec valeur testée\n";
			cout << "\tfstp %st(0)\t# Vide la constante de la pile\n";
			cout << "\taddq $8, %rsp\t# Libère la mémoire temporaire\n";
			cout << "\tje Cas" << caseLabels[i].index << "\n";
		}
	
		cout << "\tfstp %st(0)\t# Vide la valeur testée (%rax)\n";
		cout << "\taddq $8, %rsp\t# Libère la mémoire de %rax\n";
	}
	else if(typeexp == BOOL)
	{
		for (int i = 0; i < caseLabelCount; ++i)
		{
			if (strcmp(caseLabels[i].value, "TRUE") == 0)
			{
				cout << "\tpop %rax\t# \n";
				cout << "\tcmpq $0, %rax\t# Comparaison avec TRUE\n";
				cout << "\tjne Cas" << caseLabels[i].index << "\n";
				cout << "\tpush %rax\t# \n";
			}
			else if (strcmp(caseLabels[i].value, "FALSE") == 0)
			{
				cout << "\tpop %rax\t# \n";
				cout << "\tcmpq $0, %rax\t# Comparaison avec FALSE\n";
				cout << "\tje Cas" << caseLabels[i].index << "\n";
				cout << "\tpush %rax\t# \n";
			}
			else
				Error("Valeur booléenne attendue (TRUE/FALSE)");
		}

	}

	cout << "\tjmp " << endLabel << "\n";

	// Fin de case
	cout << endLabel << ":\n";
}





// Statement := AssignementStatement | IfStatement | WhileStatement | ForStatement | BlockStatement
void Statement(void)
{
	if(current==ID) 
		AssignementStatement();
	else if(current==KEYWORD)
	{
		if(strcmp(lexer->YYText(),"IF")==0)
			IfStatement();
		else if(strcmp(lexer->YYText(),"WHILE")==0)
			WhileStatement();
		else if(strcmp(lexer->YYText(),"BEGIN")==0)
			BlockStatement();
		else if(strcmp(lexer->YYText(),"FOR")==0)
			ForStatement();
		else if(strcmp(lexer->YYText(),"DISPLAY")==0)
			DisplayStatement();
		else if(strcmp(lexer->YYText(),"CASE")==0)
			CaseStatement();
	}
	else
		Error("Statement attendu...");
}

// StatementPart := Statement {";" Statement} "."
void StatementPart(void){
	cout << "\t.text\t\t# The following lines contain the program"<<endl;
	cout << "\t.globl main\t# The main function must be visible from outside"<<endl;
	cout << "main:\t\t\t# The main function body :"<<endl;
	cout << "\tmovq %rsp, %rbp\t# Save the position of the stack's top"<<endl;
	Statement();
	while(current==SEMICOLON){
		current=(TOKEN) lexer->yylex();
		Statement();
	}
	if(current!=DOT)
		Error("caractère '.' attendu");
	current=(TOKEN) lexer->yylex();
}

// Program := [VarDeclarationPart] StatementPart
void Program(void){
	if(strcmp(lexer->YYText(),"VAR")==0)
		VarDeclarationPart();
	StatementPart();	
}

int main(void){	// First version : Source code on standard input and assembly code on standard output
	// Header for gcc assembler / linker
	cout << "\t\t\t# This code was produced by the CERI Compiler"<<endl;
	cout << "\t.data"<<endl;
	cout << "FormatString1:\t.string \"%llu\"\t# used by printf to display 64-bit unsigned integers"<<endl; 
	cout << "FormatString2:\t.string \"%lf\"\t# used by printf to display 64-bit floating point numbers"<<endl; 
	cout << "FormatString3:\t.string \"%c\"\t# used by printf to display a 8-bit single character"<<endl; 
	cout << "TrueString:\t.string \"TRUE\"\t# used by printf to display the boolean value TRUE"<<endl; 
	cout << "FalseString:\t.string \"FALSE\"\t# used by printf to display the boolean value FALSE"<<endl; 
	// Let's proceed to the analysis and code production
	current=(TOKEN) lexer->yylex();
	Program();
	// Trailer for the gcc assembler / linker
	cout << "\tmovq %rbp, %rsp\t\t# Restore the position of the stack's top"<<endl;
	cout << "\tret\t\t\t# Return from main function"<<endl;
	if(current!=FEOF){
		cerr <<"Caractères en trop à la fin du programme : ["<<current<<"]";
		Error("."); // unexpected characters at the end of program
	}

}