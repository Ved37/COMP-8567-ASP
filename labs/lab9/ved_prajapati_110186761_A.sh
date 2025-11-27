#!/bin/bash

file="check.txt"
#checking if there is write permisson on check.txt
if [ -w $file ]; then
	#if the file is not empty
	if [ -s	 $file ]; then
		echo "The size of check.txt > 0, the output of ls will now be appended"
		ls >> $file #add output of ls into the file
	#if the file is empty
	else
		echo "The size of check.txt = 0, the output of ls will now be newly appended"
		ls >> $file # add the output ls into the file
	fi
#if it does not have write permission
else
	chmod +w $file #give the file write permission
	echo "Write permission has been granted" #print the message.x
fi
