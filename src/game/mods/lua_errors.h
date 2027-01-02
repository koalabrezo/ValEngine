// Goes before each file of Lua (CMakeLists.txt). Its own errors stop where the code asks, in pcall; any other exception goes through: it is how a
// mod that takes too long is stopped, whatever it catches.
#pragma once
#define LUAI_THROW(L, c) throw(c)
#define LUAI_TRY(L, c, a) try { a } catch (struct lua_longjmp*) { if ((c)->status == 0) (c)->status = -1; }
#define luai_jmpbuf int
// The time limit of a mod is a hook that Lua calls after some of its own instructions, and a whole library function is a single one. So the
// calls of C functions, and the loops inside them that can go on for long, count here too, by what they cost (n), and call the same hook.
inline thread_local unsigned luai_spent = 0;
#define luai_spend(L, n) ((void)((luai_spent += unsigned(n)) >= 1024 && (luai_spent = 0, lua_gethook(L)) ? (lua_gethook(L)(L, nullptr), 0) : 0))
