#!/bin/bash

set -e
./generate_c++.sh
ruby -I. Generator.rb

# Same major version as the format check in .github/workflows/format.yml
clang-format -i ../src/C++/FixCommonFields.h ../src/C++/FixFieldNumbers.h ../src/C++/FixFields.h ../src/C++/FixValues.h
