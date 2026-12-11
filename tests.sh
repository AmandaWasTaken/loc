#! /usr/bin/env bash


## This is probably obvious but files with no content are not counted
## towards the total line count which is why the empty test files can appear 
## to be "missing"

FATAL() {
	printf "FATAL: ${1}" && exit 1
}

create_test_files() {

	local testdir="./testdata"
	local count=0

	local slash_comment_extensions=("c" "java" "rs")
	local pound_comment_extensions=("py" "rb" "pl")

	mkdir -p "$testdir"

	# Create generic code files
	for ext in "${slash_comment_extensions[@]}"; do
		local filename="${testdir}/test.${ext}"
		
		if [[ ! -f "$filename" ]]; then
			printf "Creating ${filename}\n"
			touch "$filename" 
			printf "// Test comment\n" > "${filename}"
			printf "Non-comment line" >> "${filename}"
			(( count++ ))
		fi
	done

	for ext in "${pound_comment_extensions[@]}"; do
		local filename="${testdir}/test.${ext}"
	
		if [[ ! -f "$filename" ]]; then
			printf "Creating ${filename}\n"
			touch "$filename" 
			printf "# Test comment\n" > "${filename}"
			printf "Non-comment line" >> "${filename}"
			(( count++ ))
		fi
	done

	# Create extensionless shebang files	
	if [[ ! -f "${testdir}/bashtest" ]]; then
		printf "Creating ${testdir}/bashtest" 
		touch "${testdir}/bashtest"
		printf "#! /usr/bin/sh\n" > "${testdir}/bashtest" 
		chmod +x "${testdir}/bashtest" 
		(( count++ ))
	fi

	printf "\n${count} new test files created in ${testdir}\n\n"
}

create_test_files || FATAL "Error while creating tests"
make dev || FATAL "Compile error"
./bin/loc ./testdata/* || FATAL "Runtime error"

