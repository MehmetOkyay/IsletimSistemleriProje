all: derle calistir

derle:
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/main.c -o ./src/main.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/config.c -o ./src/config.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/buffer.c -o ./src/buffer.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/common/utils.c -o ./src/common/utils.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/producer.c -o ./src/producer.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/consumer.c -o ./src/consumer.o
	gcc -Wall -Wextra -std=gnu11 -O2 -pthread -Isrc -c ./src/deadlock.c -o ./src/deadlock.o
	gcc ./src/main.o ./src/config.o ./src/buffer.o ./src/common/utils.o ./src/producer.o ./src/consumer.o ./src/deadlock.o -o ./sim -pthread

calistir:
	./sim configs/ornek.txt

.PHONY: all derle calistir
