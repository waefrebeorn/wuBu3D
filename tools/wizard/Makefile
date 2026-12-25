CC=gcc
CFLAGS=-std=c11 -O2 -Wall -Wextra
all: cast_test shot cartoon test_all test_sweep example
cast_test: cast_test.c wu_obj.c wu_obj.h
	$(CC) $(CFLAGS) -o $@ cast_test.c wu_obj.c -lm
shot: shot.c wu_obj.c wu_obj.h wu_place.h
	$(CC) $(CFLAGS) -o $@ shot.c wu_obj.c -lm
cartoon: cartoon.c wu_obj.c wu_obj.h wu_place.h wu_walk.h wu_timeline.h wu_vfx.h
	$(CC) $(CFLAGS) -o $@ cartoon.c wu_obj.c -lm
test_all: test_all.c wu_obj.c wu_obj.h wu_png.h wu_level.h wu_place.h wu_walk.h wu_weights.h wu_timeline.h wu_vfx.h wu_dae.h wu_texsample.h wu_nodes.h wu_retarget.h wu_span.h
	$(CC) $(CFLAGS) -o $@ test_all.c wu_obj.c -lm
check: all
	./test_all
	./test_sweep
	./cast_test ../../assets/cast_models /tmp/cast_contact.ppm
	./example
clean:
	rm -f cast_test shot cartoon test_all
test_sweep: test_sweep.c wu_weights.h wu_timeline.h wu_vfx.h wu_walk.h
	$(CC) $(CFLAGS) -o $@ test_sweep.c -lm
example: example.c wu_obj.c wu_wizard.h wu_place.h
	$(CC) $(CFLAGS) -o $@ example.c wu_obj.c -lm
