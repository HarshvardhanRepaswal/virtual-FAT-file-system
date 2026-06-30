all: diskmanager foosh

diskmanager:
	gcc diskmanager.c -o diskmanager

foosh:
	gcc foosh.c -o foosh

run:
	./diskmanager create
	./foosh

stop:
	./diskmanager remove
	rm -f diskmanager foosh

clean:
	rm -f diskmanager foosh