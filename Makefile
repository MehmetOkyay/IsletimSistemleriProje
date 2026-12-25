all: derle calistir

derle:
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/main.c -o ./src/main.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/config.c -o ./src/config.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/buffer.c -o ./src/buffer.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/common/utils.c -o ./src/common/utils.o
	gcc ./src/main.o ./src/config.o ./src/buffer.o ./src/common/utils.o -o ./sim -pthread

calistir:
	./sim configs/ornek.txt

.PHONY: all derle calistir
