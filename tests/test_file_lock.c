#include <ttypt/stele.h>

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
	printf("=== test_file_lock: Canonical Fixed-Inode OS Advisory File Lock ===\n");

	char tpl[] = "/tmp/stl_flock_XXXXXX";
	assert(mkdtemp(tpl) != NULL);

	char lock_path[512];
	snprintf(lock_path, sizeof(lock_path), "%s/.test.lock", tpl);

	/* 1. Non-existent lock file reports not held and is not created by probe */
	assert(stl_file_lock_is_held(lock_path) == 0);
	struct stat st0;
	assert(stat(lock_path, &st0) != 0 && errno == ENOENT);

	/* 2. Acquire, verify fixed inode + held probe, release preserves inode */
	stl_file_lock_t lk = STL_FILE_LOCK_INIT;
	assert(stl_file_lock_try(lock_path, &lk) == 0);
	assert(lk.fd >= 0);

	/* Verify FD_CLOEXEC is set */
	int fd_flags = fcntl(lk.fd, F_GETFD);
	assert(fd_flags >= 0 && (fd_flags & FD_CLOEXEC) != 0);

	struct stat st1;
	assert(stat(lock_path, &st1) == 0);
	assert(stl_file_lock_is_held(lock_path) == 1);

	/* Second try while held returns 1 (busy) */
	stl_file_lock_t lk2 = STL_FILE_LOCK_INIT;
	assert(stl_file_lock_try(lock_path, &lk2) == 1);
	assert(lk2.fd == -1);

	stl_file_lock_release(&lk);
	assert(lk.fd == -1);
	assert(stl_file_lock_is_held(lock_path) == 0);

	/* Inode stays identical across release and re-acquire (never unlinked) */
	struct stat st2;
	assert(stat(lock_path, &st2) == 0);
	assert(st1.st_ino == st2.st_ino);

	assert(stl_file_lock_try(lock_path, &lk) == 0);
	struct stat st3;
	assert(stat(lock_path, &st3) == 0);
	assert(st1.st_ino == st3.st_ino);
	stl_file_lock_release(&lk);

	/* 3. Cross-process exclusion + instant recovery on SIGKILL */
	int ready_pipe[2];
	assert(pipe(ready_pipe) == 0);
	pid_t child = fork();
	assert(child >= 0);
	if (child == 0) {
		close(ready_pipe[0]);
		stl_file_lock_t clk = STL_FILE_LOCK_INIT;
		if (stl_file_lock_try(lock_path, &clk) != 0) _exit(2);
		char b = 'R';
		if (write(ready_pipe[1], &b, 1) != 1) _exit(3);
		close(ready_pipe[1]);
		for (;;) pause();
	}
	close(ready_pipe[1]);
	char sig = 0;
	assert(read(ready_pipe[0], &sig, 1) == 1 && sig == 'R');
	close(ready_pipe[0]);

	/* Parent sees contention while child holds lock */
	assert(stl_file_lock_is_held(lock_path) == 1);
	assert(stl_file_lock_acquire(lock_path, 60, &lk) == 1);

	/* SIGKILL child: kernel releases flock immediately */
	assert(kill(child, SIGKILL) == 0);
	int status = 0;
	assert(waitpid(child, &status, 0) == child);

	uint64_t t0 = stl_now_ms();
	assert(stl_file_lock_acquire(lock_path, 500, &lk) == 0);
	uint64_t elapsed = stl_now_ms() - t0;
	assert(elapsed < 200);
	stl_file_lock_release(&lk);

	/* 4. O_CLOEXEC: child spawned via exec while parent holds lock does NOT keep lock pinned */
	assert(stl_file_lock_try(lock_path, &lk) == 0);
	pid_t sleeper = fork();
	assert(sleeper >= 0);
	if (sleeper == 0) {
		execlp("sleep", "sleep", "5", (char *)NULL);
		_exit(127);
	}
	stl_sleep_ms(30);
	stl_file_lock_release(&lk);
	/* Even while exec'd child is still running, lock MUST be free now */
	assert(stl_file_lock_is_held(lock_path) == 0);
	assert(stl_file_lock_try(lock_path, &lk) == 0);
	stl_file_lock_release(&lk);
	kill(sleeper, SIGKILL);
	waitpid(sleeper, &status, 0);

	/* 5. Empty 0-byte file does NOT wedge acquisition */
	int efd = open(lock_path, O_WRONLY | O_TRUNC);
	assert(efd >= 0);
	close(efd);
	assert(stl_file_lock_try(lock_path, &lk) == 0);
	stl_file_lock_release(&lk);

	/* 6. Fatal OS error fails closed (<0) immediately without spinning */
	char bad_path[512];
	snprintf(bad_path, sizeof(bad_path), "%s/nonexistent_subdir/.lock", tpl);
	uint64_t t1 = stl_now_ms();
	assert(stl_file_lock_acquire(bad_path, 2000, &lk) < 0);
	assert(stl_now_ms() - t1 < 200);

	unlink(lock_path);
	rmdir(tpl);
	printf("ALL test_file_lock ASSERTIONS PASSED!\n");
	return 0;
}
