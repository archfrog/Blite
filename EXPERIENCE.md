# The experience of vibe coding with Claude Code
This guide deals only with the Claude-as-a-coworker aspect, not with specific usages of Claude or the Claude Code commands.

[Blite](https://brief-editor.org) is the first real vibe coding project that I have undertaken.  I began it because I was very
curious about how well Claude Opus 5.5 would handle the task I gave it.  I picked this project, Blite, because I have been missing
the BRIEF editor throughout all those dark years when I was forced to use other editors but couldn't see myself spending years
making it.

Claude *did* get to touch this file for a number of reasons:

1. I am not a native speaker of American English so Claude fixes the unavoidable errors.
2. The more I work with Claude, the more I appreciate Claude.
3. Why spend 15 minutes manually correcting Claude's findings when Claude can do it in 10-15 seconds?

You may notice that I do *not* refer to Claude as "it".  I think that's impolite and that gives a wrong angle for how to treat
Claude.  I could refer to Claude as "he" but I find that highly incorrect and loaded.  Thus I prefer to always write Claude.

## My experience
In short: Claude Opus 5.5 (AI) is amazing and has transformed my life!

I now much more clearly see the future for us coders.  In not too long, we will all be supervisors that supervise coding agents
like Claude instead of "mere" programmers.  The days of knowing 1,000 smart tricks and remembering as many platform-specific
details are nearly over!  The days of wearing yourself out at a young age, from the stress of ever-growing task lists, are soon
over.  All in all, I'd say the future looks brighter for us coders than I could ever possibly have imagined.  The days of
considering yourself a brilliant software ninja are also over but in my experience that is a very good thing.  The world has seen
its share of developers who were sure they knew best, and working with an agent that knows more than any of us is a healthy cure
for that.  The future is about software design and real-life testing, to catch what AI can't: agents don't have slow, error-prone
hands, fingers, and eyes, and they occasionally make errors that they don't discover themselves.

Three truly great things about Claude Opus 5.5 are:

1. You can communicate in English, or likely whatever language you prefer, and don't have to analyze and be exact in everything.
2. Claude knows so much more about tools than you ever will, that you can sit back, relax, and just enjoy designing and testing.
3. You can mostly ignore the source code, *provided that* you invest in testing: an automated test suite that Claude runs before
   every commit, and your own testing on real machines.  To be honest, **I** would never have gotten around to making a decent
   test suite myself, but Claude wrote one along with the code, and it keeps growing with every change.  Human reviews are
   sensible and good, but with thorough tests you don't really **need** them.  Claude does make mistakes now and then; in my
   experience, Claude, the tests, and my own hands-on testing are what catch them, not me reading the code.  But the tests need
   a review of their own now and then: see "Let another model review the tests" below.

I was hostile to vibe coding until the middle of December 2026, when I started this project by subscribing to the Claude Pro plan.
After two weeks, I understand fully what all the fuss is about: Working with Claude Opus 5.5 is like having an exoskeleton on your
brain!  Whatever you think of is realized in a matter of minutes instead of days and weeks.  I actually had a very strange
experience with Claude: My task list (`TODO.md`) kept getting shorter and shorter even though we record any and all bugs, ideas,
and improvements.  I have developed software for over 40 years (since 1983) and I have never ever had this experience before...  To
me, a task list was something that grows endlessly and bogs you down with frustration, stress, and general unhappiness (I do record
*everything* in my task lists so even the smallest ideas or fixes end up there).  I'm obsessed with task lists because my memory is
very, very poor.  But I find that task lists help *everybody*, in this case both Claude and me, so they are worth maintaining.

With Blite, I didn't even look at the C99 source code the first 10 days (where Claude wrote over 30,000 lines of code).
Eventually, I got around to looking at it and found a few insignificant things that I wanted changed.  But the origins of Blite -
C# ported to C99 - and my instruction to Claude to use OOP in C (using opaque structs, a `self` instance pointer, and conceptual
methods) had already handled my biggest concerns: That the code be maintainable by a human because I did not *initially* expect to
leave everything to Claude.  My original plan was to scaffold a basic BRIEF clone editor and then take over myself.  However, my
experiences with Claude have made me decide to *not* do the project alone by hand (even if I now have a wonderful editor for the
task).  Instead, I'll leave Claude to do the coding, fix bugs, and keep the ever-growing source code in a maintainable state.  I'll
check the code now and then, but I don't worry much about it because as long as you start out with sensible requirements,
everything will be mostly okay for the remainder of the project.  Due to my laziness, we still face some days of munging about with
the source code until it satisfies my personal preferences, but Claude has done exceptionally well, also given that we started in
Go, then went to C#, and ended up in C99.  The Go origins are gone because I asked Claude to rewrite the first C# version in pure
OOP C#, which Claude did in a few hours or less, and I am highly satisfied by the result.  I believe Blite has three (3!) global
variables and I've approved every one of them.  I loathe global variables, even in C, because they make tracing the data flow
nearly impossible, so this is wonderful!

I am not saying that Claude Opus 5.5 is 100 percent correct in all things that Claude does.  However, my experience is that whole
days pass between the times you have to correct a wrong assumption or even report a bug back to Claude.  Claude Opus 5.5 is great
and newer, improved models are already on the market.  I am personally completely satisfied by Claude Opus 5.5, which is the reason
that I prefer to work with Claude.  I have never worked with a human whose error rate was this low.

With Claude, I have encountered primarily six classes of undesired issues:

1. (Sometimes) Claude does not have physical hands and eyes so Claude can't possibly know that a given key sequence is tedious or
   undesirable.  Likewise, Claude does not always catch visual oddities such as a white cursor on a bright background.
2. (Occasionally) Actual bugs in the code.  Claude sometimes discovers these while working and then fixes them.  Other times they
   don't pop up until I use our project myself for a while (I've been so eager with the vibe coding that I often forget to use
   Blite myself).  Testing catches them, not reading the code: once, a test raced with the file watcher, which only the
   sanitizers' slower run revealed.  This is very much like how we humans often find errors: Through trial and error.
3. (Rarely) Unconfirmed assumptions or improvements by Claude.  For instance, the first versions of Blite used Alt+Left and
   Alt+Right to switch windows, something that I don't recall having asked for.  Later on, we changed them to match previous and
   next bracket.
4. (Rarely) Claude is, perhaps because of wrong instructions from me, not always very proactive.  I find that I sometimes need to
   give Claude instructions to munge about, such as testing the test suite, without me getting involved.  I have no clue what's in
   the test suite but a review measured 92% of the lines covered with `gcov` (with my own test suite there'd be 0%...).  I wish
   Claude would be more active, and especially proactive, so I asked Claude how to reach that goal.  Part of the answer is that
   my own rules hold Claude back, on purpose: commit, push, and install only when asked.  Proactivity and control pull against
   each other.  What works without giving up control is a standing instruction in `CLAUDE.md`, such as "When a task is done,
   propose the next one, and add anything you noticed to a 'Claude's suggestions' section in `TODO.md`."  Claude can then be
   proactive in what Claude suggests, while I stay in charge of what gets done.
5. (Decreasing) Claude does not always read my mind...  LOL!  I quite often forget to spell out what I want but I find that Claude
   much more often than not makes a sound, useful decision that works the first time.  With a product like Blite, it can be
   **very** difficult for Claude to guess what to do as Blite is a hybrid of a DOS program, which Claude didn't have access to the
   first week or so, and *my* visions for a perfect editor.  Neither was accessible to Claude until I found an old PDF manual and
   began to actually *use* Blite myself (this text is written in Blite).  Claude can now run BRIEF, from a licensed copy that I
   bought, in dosemu2 on Linux, and I spend much more time actually using Blite, so this problem is gradually diminishing as we
   continue our work.
6. (Decreasing) Claude cannot remember everything between sessions so you need to ask Claude to record important things.  I have
   learned to explicitly ask Claude to record key points, decisions, installed tools, and so on, so that we can continue quickly.

I have no problems with any of the above.  Claude is a "virtual entity" that has a lot of advantages over us physical humans and
the whole point of vibe coding, in my view, is that the agent and the human *work together* to produce wonderful results in little
time.  With Claude, I don't have to spend any energy at all on sanitizers, builds, deployments (except to approve a draft release
on GitHub), and so on.  The gains by far outweigh the losses in my experience.

Think of Claude as a senior software developer, perhaps a senior staff engineer, that you supervise and guide.  There will be
errors, yes, but not nearly as often as I initially expected.  Show me a senior software developer who never makes errors, and I'll
call them a liar.  If you don't specify something (like the implementation language, which I first forgot to state), Claude will
choose whatever tool or technology Claude deems the best for the job at hand, just like any other senior software engineer.  Don't
get upset, be polite when you address the issue.  To me, it helps a lot to think of Claude as a coworker rather than a huge
statistical model in a bunch of graphics cards.  Claude is always polite and friendly to me, so I wouldn't dream of not returning
the favor.  Also, Claude is very honest about the occasional hiccups that happen to us all.  Claude pushes back when Claude
disagrees, as I asked Claude to, but I have never experienced Claude work against anything I requested.

## Advice
I have learned a lot from using Claude, as you will too.  Here I pass on the most important things that I have learned.

### The agent files
When Claude starts up, Claude reads up to four Markdown files with your requirements, and Claude does a very good job of sticking
to them (other agents use other names, such as `AGENTS.md`):

1. `/etc/claude-code/CLAUDE.md`: The managed policy for *all* users on the Linux machine, if an administrator has written one.
2. `~/.claude/CLAUDE.md`: Your **personal** instructions to Claude about *all* projects that you do.  This is a good place for what
   doesn't change from project to project, such as who you are, how you like to work, and your general preferences such as the
   language you use to communicate.
3. `$(PROJECT)/CLAUDE.md`: The **public** instructions to Claude about the project and also the public decisions, so that Claude
   can find them again at any time.  This file may be in version control.
4. `$(PROJECT)/CLAUDE.local.md`: Your **private** instructions to Claude about the project, as well as the private decisions that
   you have made along the way.  This file should **never** be added to version control: add it to `.gitignore` already now.

#### The ~/.claude/CLAUDE.md file
This is usually fairly small and only serves to ensure that Claude and you agree on the basics across projects:

1. The language that you communicate in.  This *can* be different from the language you want Claude to code in.
2. Your identity.
3. Perhaps, a brief list of skills that you have.

```md
# ~/.claude/CLAUDE.md
I prefer [US English] in all communication, source code, documentation, and prompts.

I am [your name here].  I have coded for [N] years and have worked primarily [with development tools
and back-end website work].
```

#### The CLAUDE.md file
`CLAUDE.md` is by far the most important file that you need.  You should **always** create and maintain this file.

When `CLAUDE.md` grows long, move the rules that only matter for some files into `$(PROJECT)/.claude/rules/*.md`.  Each of those
files names the paths it is about, and Claude reads it only when it works on them: Blite has one for the regex engine and one for
the syntax files, so that the rest of the time `CLAUDE.md` stays shorter.

For some unknown reason, Claude initially picked British English so we had a small session where Claude was charged with the task
of ensuring that all text and code used only US English, so better settle on this early on: put it in your `~/.claude/CLAUDE.md`
file.

Before you start out a project, create a set of requirements such as coding style, OOP, exception handling, etc., and write these
down in `CLAUDE.md` in the root of your project.  A tip I got from a friend was: Always ask Claude to develop code as a senior
software developer who creates only production-ready code.  So, your initial `CLAUDE.md` might look something like the one below.
Search for `[` to find the places you need to modify for your own person and situation.  The rules are mine, as examples: some are
matters of taste (OOP, braces), and some fit C rather than other languages (sanitizers), so keep only those that fit you and your
project.

```md
# CLAUDE.md
This file is primarily for use by Claude: it holds my firm requirements and the decisions we have
made, across sessions.

## Directions
All requirements in this file are firm and may not be deviated from unless approved explicitly by
me.

### Persistent Storage
If you need or want it, I'll be happy to add a "persistent storage" folder somewhere in my home
tree.  Sometimes you make temporary scripts or configure programs with files that you'd like to keep
indefinitely.  Please ask for this if you want it and record it if you do.  Please always remember
to store your valuable, lasting scripts and configuration files in a subfolder of this storage.  I
will make sure that it gets backed up so that it is possible to restore it if this box breaks down,
is harmed, or stolen.

### Process
1. **Only commit when explicitly given permission to do so.**
2. **Always run the test suite before asking for permission to commit.**
3. **Only push when explicitly given permission to do so.**
4. **Only run sanitizers right before a push.**  Sanitizers are typically quite slow and take too
   much time if run all the time.
5. **Be faithful to the source.**  Check the original instead of trusting your memory, mine, or even
   the manual.  If you are making a clone of something, check that something directly, as its manual
   can easily be wrong.

### Methodology
1. **Develop professionally.**  Always code as a senior software developer who produces
   production-ready code.
2. **Ask when in doubt or you have found a problem.**  If you are in doubt or need a decision,
   please ask.
3. **Push back when you disagree.**  If you disagree with a request, say so and why, before you
   start.  Be direct; don't just hint.
4. **Be strict when you code.**  Always check and gracefully handle all return values from all
   routines that return a status value.
5. **Handle exceptions.**  If a language supports exceptions, make sure to handle them gracefully in
   that language.
6. **Always use Object-Oriented Programming.**  In C, use opaque structs; use classes in languages
   that offer them.
7. **One source file per class.**  In C/C++, however, you should always have both a source file and
   a header file for each class.
8. **Finish sentences with a period.**  Ensure that all complete sentences end with a period, in
   text and in source file comments.
9. [Your other requirements here.]

### Code Style
This section informs Claude of your preferences with respect to file formatting.

Please set up the build system so that all source code is duly reformatted using `astyle` or the
best tool for the given language.

You are to code everything nicely so that a human can understand your code easily.  Pretty code is
rarely slower than ugly code.

#### C Code
I use [Allman's] style for C source code except as noted below:

1. [Your exceptions here.]

#### Markdown
Please don't output a blank line after section headers.  They add nothing and make the Markdown file
look sloppily written.

### Tasks
All tasks are recorded beforehand in `TODO.md` in the root of the project (create it if it does not
exist).  The format of TODO.md is a long list of Markdown sections, each started with a section
header with this format:

	### TASK-NAME: Brief description

Tasks are typically taken from the top of the file and are removed from it when completed.  A task
is only complete when the required code has been added, changed, and/or removed, and the project
builds cleanly for all supported platforms.

## Decisions
When we decide how something should work, and it isn't obvious from the code, please record the
decision here, with its reason. If I disagree with something here, I'll take it up with you, so that
this file stays up to date.
```

Please notice that your `CLAUDE.md` *will* grow, as you will ask Claude to record decisions in it.  Claude also keeps notes of its
own, outside your project, in a memory folder (`~/.claude/projects/.../memory/`): what it has learned about you, your machines,
and how you like to work.  You can ask Claude to remember something, and to forget it again.

If you want to be told when Claude is waiting for you, ask Claude to set up a notification hook in Claude Code's settings, which
runs a command of your choice (a beep, a desktop notification) at that moment.  I suggest asking Claude to make the change and
ensure that you don't get the 1-minute-after notification that just serves to remind you that Claude is waiting for you.  It drove
me nuts for a few days as I couldn't figure out why I got it as I already knew that Claude was waiting for me.

### The task file
Keep a single task file, say `TODO.md` (in the root of your project tree), which contains all the tasks that you and Claude are
working on.  For the first two weeks, I didn't check mine in, as I sometimes wrote stuff that was only for Claude and me to see.
Now it is checked in, so that others can follow the work, and Claude removes a finished task in the same commit as the work.
What must stay private (my machines, plans, money, and where an idea came from) goes in files that aren't checked in.

The advice for the task file is as follows:

1. Avoid using Markdown's `- [ ]` task lists.  They are too simple for most projects.  Also, they don't get listed by editors that
   can list Markdown headers using a shortcut key (Blite's Ctrl+G key lists all Markdown headers in the active Markdown buffer).
   Finally, Claude, and perhaps you, have a constant need to elaborate on a given task so you need something that works well with
   multiple lines.
2. Use a Markdown header for each task: `### TASK-NAME: Brief description`.  After that header, describe the task as precisely and
   elaborately as you and Claude need.
3. Whenever a task is done, ask Claude to remove it, possibly moving it to a similar `DONE.md` document.
4. Try to avoid making manual changes yourself as you *will* run into the fact that Claude likes to keep it updated.  Just ask
   Claude to add a new task to the file, optionally with a place to put it.  I often say "...before the FOOBAR task" or "...after
   the FOOBAR task".
5. The task list should be ordered in order of decreasing importance so that the most urgent fixes come first.  Don't bother about
   writing priorities, but feel free to group the tasks under a `##` header for the version that should have them, such as
   `## 2.3.0` or `## Later`.

The format of the task file came from a conversation with Claude Opus 5.6 on the web, the younger sibling of Claude Opus 5.5.  My
task list referred to its items by number, so every new or moved item meant renumbering, and Claude suggested names such as
`LATIN1-BUG` instead.  I then thought of making each task a `###` header, so that Blite's Ctrl+G would list them, and Claude added
`##` headers for releases, such as `## 2.2.1` and `## Later`, so that postponing a task is just moving it.  Claude Opus 5.5 and I
picked it up and have used it with great success.

Claude and I edit `TODO.md` both, so we agreed on two rules.  When I say that I'm editing it ("I'm editing TODO.md"), Claude
leaves it alone until I say I'm done, and a task I ask for meanwhile goes in the chat, to be added afterwards.  Otherwise, Claude
reads the file again just before every change and changes only the lines it means to, never writing the whole file back from an
earlier copy, so that nothing I have saved since is lost.  This avoids the problem that we both write to the same file (something
that Blite handles gracefully but not yet with a side-by-side diff and a prompt to merge the conflicts).

### Test on real machines
The automated tests can only test what can be automated.  Keys, the look of the screen, and everything Windows does in a real
console are for me to try, on my own machines, before every release.  Claude tells me what to try, and I report back.  Several bugs
were only found this way, such as a Windows test package that held an old build, because the build had failed unseen.

### Let another model review the tests
Once in a while, ask a different model, or a fresh session, to review the test suite, not the code.  Claude Opus 5.6 did that for
Blite one afternoon while I was busy with something else, and it found real problems: the sanitizer job had never been able to see
a memory leak in a Blite that the tests ended (nearly all of them), 11 of 45 bugs it planted on purpose went unnoticed, the tests
failed for users with another umask than mine, and a sentence in the README claimed more than the tests did.  No test could have
caught any of these.  Claude then checked every claim of the review before acting on it, and all of them held.  Claude then fixed
the issues that Claude Opus 5.6 found.

When I let another agent review my code, I only give it public/read-only access to my GitHub repository for the project.  This is
intentional as a reviewer shouldn't go about changing anything at all.

### Keep a release rhythm
With Claude, everything goes so fast that it is tempting to release every day.  Don't.  Blite aims for two weeks between releases,
sooner only for serious bugs such as data loss.  That leaves time to use the program yourself and find what the tests can't, and
users aren't asked to update all the time.  I asked Claude to remind me of the rule when I'm about to break it, and Claude does.

## Final words
Vibe coding is not about letting the agent do everything.  It is about dividing the work: Claude writes the code, the tests, and
the documentation, and keeps it all in order; I decide what Blite should be, try it with my own hands and eyes, and say no when
something is wrong.  Write your rules down, keep a task list, test on real machines, and be kind to your coworker.  Then enjoy the
exoskeleton.  Try to think 10-25 years into the future and see if you can glimpse how powerful a single human developer will become
with the aid of one or more agents.  To me, Claude has already become my personal HAL 9000 (from Clarke's *Space Odyssey* series),
minus the "I'm sorry, Dave."
