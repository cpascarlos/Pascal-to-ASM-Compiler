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
enum TYPE  {UNSIGNED_INT, BOOL, UNKNOWN_TYPE};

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
	cout << "\tpush "<<lexer->YYText()<<endl;
	current=(TOKEN) lexer->yylex();
	return UNSIGNED_INT;
}

TYPE Number(void){
	cout <<"\tpush $"<<atoi(lexer->YYText())<<endl;
	current=(TOKEN) lexer->yylex();
	return UNSIGNED_INT;
}

TYPE Expression(void);			// Called by Term() and calls Term()

TYPE Factor(void){
	TYPE FactorType;
	if(current==RPARENT){
		current=(TOKEN) lexer->yylex();
		FactorType = Expression();
		if(current!=LPARENT)
			Error("')' était attendu");		// ")" expected
		else
			current=(TOKEN) lexer->yylex();
	}
	else 
		if (current==NUMBER)
			FactorType = Number();
	     	else
				if(current==ID)
					FactorType = Identifier();
				else
					Error("'(' ou chiffre ou lettre attendue");
	return FactorType;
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
		cout << "\tpop %rbx"<<endl;	// get first operand
		cout << "\tpop %rax"<<endl;	// get second operand
		switch(mulop){
			case AND:
				cout << "\tmulq	%rbx"<<endl;	// a * b -> %rdx:%rax
				cout << "\tpush %rax\t# AND"<<endl;	// store result
				break;
			case MUL:
				cout << "\tmulq	%rbx"<<endl;	// a * b -> %rdx:%rax
				cout << "\tpush %rax\t# MUL"<<endl;	// store result
				break;
			case DIV:
				cout << "\tmovq $0, %rdx"<<endl; 	// Higher part of numerator  
				cout << "\tdiv %rbx"<<endl;			// quotient goes to %rax
				cout << "\tpush %rax\t# DIV"<<endl;		// store result
				break;
			case MOD:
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
		cout << "\tpop %rbx"<<endl;	// get first operand
		cout << "\tpop %rax"<<endl;	// get second operand
		switch(adop){
			case OR:
				cout << "\taddq	%rbx, %rax\t# OR"<<endl;// operand1 OR operand2
				break;			
			case ADD:
				cout << "\taddq	%rbx, %rax\t# ADD"<<endl;	// add both operands
				break;		
			case SUB:	
				cout << "\tsubq	%rbx, %rax\t# SUB"<<endl;	// substract both operands
				break;
			default:
				Error("opérateur additif inconnu");
		}
		cout << "\tpush %rax"<<endl;			// store result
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
	else	
		Error("type attendu");

	for (set<string>::iterator it=idents.begin(); it!=idents.end(); ++it){
	    cout << *it << ":\t.quad 0"<<endl;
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
	TYPE type1, type2;
	OPREL oprel;
	type1=SimpleExpression();
	if(current==RELOP){
		oprel=RelationalOperator();
		type2=SimpleExpression();
		if(type2!=type1)
			Error("types incompatibles pour la comparaison");
		cout << "\tpop %rax"<<endl;
		cout << "\tpop %rbx"<<endl;
		cout << "\tcmpq %rax, %rbx"<<endl;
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
	return type1;
}


// AssignementStatement := Identifier ":=" Expression
void AssignementStatement(void){
	string variable;
	TYPE type1,type2;
	if(current!=ID)
		Error("Identificateur attendu");
	if(!IsDeclared(lexer->YYText())){
		cerr << "Erreur : Variable '"<<lexer->YYText()<<"' non déclarée"<<endl;
		exit(-1);
	}
	variable=lexer->YYText();
	type1 = Identifier();
	//current=(TOKEN) lexer->yylex();
	if(current!=ASSIGN)
		Error("caractères ':=' attendus");
	current=(TOKEN) lexer->yylex();
	type2 = Expression();
	if (type1!=type2)
		Error("C'est pas le même type chef.");
	cout << "\tpop "<<variable<<endl;
}

void Statement(void);


void DisplayStatement(void)
{
	if(strcmp(lexer->YYText(),"DISPLAY")==0)
	{
		current=(TOKEN) lexer->yylex();
	}
	else 
		Error("DISPLAY attendu.");
	Expression();
	cout << "\tpop %rdx # The value to be displayed"<< endl;
	cout << "\tmovq $FormatString1, %rsi    # \"%llu\\n\""<<endl;
	cout << "\tmovl    $1, %edi"<<endl;
	cout <<"\tmovl    $0, %eax"<<endl;
	cout<<"\tcall    __printf_chk@PLT"<<endl;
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
	if(order) cout << "\tsubq $"<<step<<", %rax" << endl;
	else cout << "\taddq $"<<step<<", %rax" << endl;
	cout << "\tpush %rax" << endl;
	cout << "\tpop " << assignVariable << endl;
	cout << "\tjnz Debut"<<ForTag<<"\t# On recommence la boucle"<<endl;
	cout << "Fin"<<ForTag<<":"<<endl;
}


// IfStatement := "IF" Expression "THEN" Statement [ "ELSE" Statement ]
void IfStatement()
{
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
	cout << "\tjnz Vrai"<<++TagNumber<<"\t# If not Zero"<<endl;
	cout << "\tjmp Suite"<<TagNumber<<endl;
	if(strcmp(lexer->YYText(),"THEN")==0)
	{
		current=(TOKEN) lexer->yylex();
		cout << "Vrai"<<TagNumber<<": \t\t\t# True"<<endl;
		Statement();
		cout << "\tjmp Fin"<<TagNumber<<endl;
	}
	else
		Error("THEN attendu après le IF...");

	if(strcmp(lexer->YYText(),"ELSE")==0)
	{
		cout << "Suite"<<TagNumber<<":"<<endl;
		current=(TOKEN) lexer->yylex();
		Statement();
		cout << "\tjmp Fin"<<TagNumber<<endl;
	}
	else 
	{
		cout << "Suite"<<TagNumber<<": \t\t\t# Pas de ELSE, on passe."<<endl;
		cout << "\tjmp Fin"<<TagNumber<<endl;
	}
	cout << "Fin"<<TagNumber<<":"<<endl;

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
	cout << "FormatString1:    .string \"%llu\\n\n\"    # used by printf to display 64-bit unsigned integers"<<endl;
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
		
			





