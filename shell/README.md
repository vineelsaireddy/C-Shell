Prompt & Basic Intrinsics (Part A/B):

pwd (Run a real command)

<!-- "Here's the prompt, showing user@system and the home-relative path ~." -->

hop src (Use your hop command)

<!-- "I'll use my hop intrinsic to move. You can see the prompt updates." -->

hop -

<!-- "And hop - takes me back to the previous directory, just like in bash." -->

<!-- Command Execution & History (Part B/C): -->

echo "Hello OSN"

reveal -a

<!-- "My reveal command works just like ls." -->

log

<!-- "My log command shows the history, which persists between sessions. It also correctly ignores duplicates." -->

log execute 2

<!-- "And I can re-execute commands from history." -->

<!-- Redirection & Pipelines (Part C) - The Most Important Part -->

echo "This is line 1" > testfile.txt

echo "This is line 2" >> testfile.txt

<!-- "Here is output redirection (>) and append (>>)." -->

cat testfile.txt

<!-- "You can see both lines are in the file." -->

wc -l < testfile.txt

<!-- "And here is input redirection (<). It correctly shows 2." -->

cat testfile.txt | grep "line 1"

<!-- "And here is a simple pipeline. The stdout of cat is piped to the stdin of grep." -->

Sequential & Background (Part D):

echo "First"; sleep 2; echo "Second"

<!-- "The ; operator runs commands sequentially. The shell blocks on sleep before running the second echo." -->

sleep 10 &

<!-- "With &, the job is sent to the background. The shell prints its Job ID and PID and immediately gives me a new prompt." -->

activities (Use your activities command)

<!-- "My activities command shows the 'sleep' job is 'Running'. I'll just wait for it to finish..." -->

<!-- (Press Enter a few times until the "exited normally" message appears). "And there, my reap_background_jobs function caught its exit and reported it." -->

Full Job Control (Part E)

sleep 20 (Run it in the foreground)

<!-- "I'm running a long foreground job." -->

(While it's running, press Ctrl-Z)

<!-- "I'll stop it with Ctrl-Z. My signal handler caught SIGTSTP, forwarded it to the child, and my waitpid call returned. The job is now 'Stopped'." -->

activities

<!-- "You can see it in my jobs list as 'Stopped'." -->

bg 1 (Use the job ID)

<!-- "I'll resume it in the background with bg. It's now running again." -->

activities

<!-- "See? 'Running'." -->

fg 1

<!-- "Now I'll bring it back to the foreground with fg. The shell is now blocking on it again." -->

(While it's running, press Ctrl-C)

<!-- "And now, I'll kill it with Ctrl-C. My handle_sigint handler forwarded SIGINT to the child group, killing it. But the shell itself is perfectly fine and ready for a new command." -->

Exit (Part E):

(Press Ctrl-D)

<!-- "Finally, Ctrl-D sends an EOF, which my read_input function catches. The shell prints 'logout', cleans up any remaining jobs, and exits." -->