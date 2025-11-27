#include <stdio.h>
#include <stdlib.h>

int minimum(int a, int b){
	a<b?return a:return b;
}
int (*min)(int,int);
min=minimum;
int maximum(int x,int y){
	x>y?return x:return y;
}
int (*max)(int,int);
max=maximum;
int product(int a,int b){
	return a*b;
}
int (*pro)(int,int)
int compute(
int main(){
	compute() 
}
