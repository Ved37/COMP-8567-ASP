#include <stdio.h>
#include <stdlib.h>

int main()
{
	int n,num_arr[1000],i=0;
	int *loop_ptr=&i;
	printf("Enter number of elements :");
	scanf("%d",&n);
	for(i=0;i<n;i++){ //loop through to get numbers from user
		printf("Enter number %d:",i);
		scanf("%d",(num_arr+i));
	}
	printf("\nThe Array elements in reverse are:");
	i=*num_arr+n; //getting the last element of the array
	for(i;i>=0;i--){
		printf("%d ",&i);
	}
	printf("\n");
	return 0;
}
