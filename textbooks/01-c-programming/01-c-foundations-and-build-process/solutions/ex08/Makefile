# solutions/ex08/Makefile - the Makefile of exercise 8, reproduced exactly, including its
# bug (DELIBERATE: filter.o does not list filter.h as a prerequisite). Used by decisions.sh
# to show what make really decides. The corrected rule is in solutions.md.
app: main.o sensor.o filter.o
	cc main.o sensor.o filter.o -o app

main.o: main.c sensor.h filter.h
	cc -c main.c

sensor.o: sensor.c sensor.h
	cc -c sensor.c

filter.o: filter.c
	cc -c filter.c

clean:
	rm -f app *.o
