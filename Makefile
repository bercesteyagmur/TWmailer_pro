all: twmailer-server twmailer-client

twmailer-server: servermain.cpp server.cpp server_helpers.cpp
	g++ -std=c++17 -pedantic -Wall -pthread -o twmailer-server servermain.cpp server.cpp server_helpers.cpp ldap-login.cpp -lldap -llber
	
# -pedantic =strikte Einhaltung des C++-Standards
# -Wall = all warnings
# -Wextra = extra warnings

twmailer-client: clientmain.cpp client.cpp
	g++ -std=c++17 -pedantic -Wall -o twmailer-client clientmain.cpp client.cpp

clean:
	rm -f twmailer-server twmailer-client

