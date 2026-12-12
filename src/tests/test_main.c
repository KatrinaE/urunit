// Copyright (c) 2023-2026, Nubificus LTD
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness.h"
#include "urunit.h"

int harness_failures;

int run_mode_tests(void)
{
	int start = harness_failures;

	CHECK_EQ_INT(urunit_mode_from("/init", NULL), URUNIT_MODE_INIT);
	// vz-init is gone: hull boots /init and names its root.
	CHECK_EQ_INT(urunit_mode_from("/vz-init", NULL), URUNIT_MODE_SUPERVISE);
	CHECK_EQ_INT(urunit_mode_from("/run/urunc/urunit-agent", NULL),
		     URUNIT_MODE_AGENT);
	CHECK_EQ_INT(urunit_mode_from("/run/urunc/urunit", NULL),
		     URUNIT_MODE_SUPERVISE);
	CHECK_EQ_INT(urunit_mode_from("init", NULL), URUNIT_MODE_INIT);
	CHECK_EQ_INT(urunit_mode_from("/sbin/init.bak", NULL),
		     URUNIT_MODE_SUPERVISE);
	CHECK_EQ_INT(urunit_mode_from(NULL, NULL), URUNIT_MODE_SUPERVISE);

	CHECK_EQ_INT(urunit_mode_from("/init", "agent"), URUNIT_MODE_AGENT);
	CHECK_EQ_INT(urunit_mode_from("/urunit", "init"), URUNIT_MODE_INIT);
	CHECK_EQ_INT(urunit_mode_from("/urunit", "vz-init"),
		     URUNIT_MODE_SUPERVISE);
	CHECK_EQ_INT(urunit_mode_from("/init", "supervise"),
		     URUNIT_MODE_SUPERVISE);
	// An unknown URUNIT_MODE falls back to the program name.
	CHECK_EQ_INT(urunit_mode_from("/init", "bogus"), URUNIT_MODE_INIT);
	CHECK_EQ_INT(urunit_mode_from("/init", ""), URUNIT_MODE_INIT);
	// The signal role has no name of its own: urunc asks for it through
	// URUNIT_MODE on the staged /run/urunc/urunit.
	CHECK_EQ_INT(urunit_mode_from("/run/urunc/urunit", "signal"),
		     URUNIT_MODE_SIGNAL);

	CHECK_EQ_INT(parse_signal_number("15"), 15);
	CHECK_EQ_INT(parse_signal_number("1"), 1);
	CHECK_EQ_INT(parse_signal_number("64"), 64);
	CHECK_EQ_INT(parse_signal_number("0"), -1);
	CHECK_EQ_INT(parse_signal_number("65"), -1);
	CHECK_EQ_INT(parse_signal_number("-15"), -1);
	CHECK_EQ_INT(parse_signal_number("TERM"), -1);
	CHECK_EQ_INT(parse_signal_number("15x"), -1);
	CHECK_EQ_INT(parse_signal_number(""), -1);
	CHECK_EQ_INT(parse_signal_number(NULL), -1);
	{
		char *one[] = { "urunit", NULL };
		char *bad[] = { "urunit", "TERM", NULL };

		CHECK_EQ_INT(signal_init_main(1, one), 2);
		CHECK_EQ_INT(signal_init_main(2, bad), 2);
	}

	// runc gives a process without HOME the one of its user: a temporal
	// CLI started without it fails to find its config dir and exits.
	{
		char *none[] = { "PATH=/bin", "FOO=1", NULL };
		char *has[] = { "PATH=/bin", "HOME=/custom", NULL };
		char **v;
		char *buf = NULL;

		v = env_with_home(none, "/home/temporal");
		CHECK(v != NULL && v != none);
		if (v != NULL && v != none) {
			CHECK_EQ_STR(v[0], "PATH=/bin");
			CHECK_EQ_STR(v[1], "FOO=1");
			CHECK_EQ_STR(v[2], "HOME=/home/temporal");
			CHECK(v[3] == NULL);
			free(v[2]);
			free(v);
		}
		CHECK(env_with_home(has, "/home/temporal") == has);
		v = env_with_home(NULL, "/");
		CHECK(v != NULL);
		if (v != NULL) {
			CHECK_EQ_STR(v[0], "HOME=/");
			CHECK(v[1] == NULL);
			free(v[0]);
			free(v);
		}
		// No environment list: the application inherits urunit's own
		// environment and the PATH search, so the list stays NULL and
		// HOME goes into that environment, without replacing one.
		unsetenv("HOME");
		CHECK_EQ_INT(app_env_home(NULL, "/home/temporal", &v), 0);
		CHECK(v == NULL);
		CHECK_EQ_STR(getenv("HOME"), "/home/temporal");
		CHECK_EQ_INT(app_env_home(NULL, "/other", &v), 0);
		CHECK_EQ_STR(getenv("HOME"), "/home/temporal");
		unsetenv("HOME");
		CHECK_EQ_INT(app_env_home(has, "/x", &v), 0);
		CHECK(v == has);
		// No passwd entry: runc's fallback.
		CHECK_EQ_STR(home_of_uid(4000000000u, &buf), "/");
		CHECK(home_of_uid(0, &buf) != NULL && home_of_uid(0, &buf)[0] == '/');
		free(buf);
	}

	return harness_failures - start;
}

int main(void)
{
	struct {
		const char *name;
		int (*run)(void);
	} suites[] = {
		{ "mode", run_mode_tests },
		{ "proto", run_proto_tests },
		{ "init", run_init_tests },
		{ "config", run_config_tests },
		{ "agent", run_agent_tests },
		{ "reap", run_reap_tests },
		{ "guards", run_guard_tests },
	};
	size_t i;

	for (i = 0; i < sizeof(suites) / sizeof(suites[0]); i++) {
		int failed = suites[i].run();

		printf("%-8s %s (%d failures)\n", suites[i].name,
		       failed == 0 ? "ok" : "FAIL", failed);
	}
	if (harness_failures != 0) {
		printf("FAIL: %d checks failed\n", harness_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
