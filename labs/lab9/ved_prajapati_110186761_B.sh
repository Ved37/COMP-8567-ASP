#!/bin/bash

# define variables for user input
dir=$1
ext=$2

#the dir argument should be there
if [ $# -eq 0 ]; then # this means that count of arguments is 0
	echo "Have to pass directory path as first argument"
	exit 1
fi

#check if the directory exist at first
if [ -d "$dir" ]; then
	#convert to absolute directory if relative directory name is given
	cd $dir
	abs_dir=$(pwd)

	#count number of files and subdirectories

	#if extension name is not provided
	if [ -z "$ext" ]; then # -z check if it is empty
		count=$(find "$abs_dir" -maxdepth 1 | wc -l) #counting files and subdirs
		echo "Number of files/subdir in $dir is $count"
	else
		count=$(find "$abs_dir" -maxdepth 1 -type f -name "$ext"| wc -l) #counting only file names
		echo "Number of files with extension $ext in $dir is $count"
	fi
else
	echo "No directory present, please check name of directory"
	exit 1
fi
