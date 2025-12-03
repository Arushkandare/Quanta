#!/bin/bash

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${YELLOW}Building project...${NC}"
if cmake --build build/; then
    echo -e "${GREEN}Build successful!${NC}"
else
    echo -e "${RED}Build failed!${NC}"
    exit 1
fi

echo -e "${YELLOW}Running compiler...${NC}"
if ./build/quanta ./test.qt; then
    echo -e "${GREEN}Compilation successful!${NC}"
else
    echo -e "${RED}Compilation failed!${NC}"
    exit 1
fi

echo -e "${YELLOW}Executing generated program...${NC}"
./out
exit_code=$?

echo -e "${YELLOW}Exit code: ${NC}${exit_code}"