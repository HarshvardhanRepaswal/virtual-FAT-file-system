all: diskmanager foosh

diskmanager:
	gcc diskmanager.c -o diskmanager

foosh:
	gcc foosh.c -o foosh

clean:
	rm -f diskmanager foosh