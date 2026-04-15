#include <ldap.h>
#include <string>
#include <iostream>

bool ldap_login(const std::string &username, const std::string &password)
{

    std::cout << "[LDAP] LOGIN START for user: " << username << std::endl;
    // LDAP config
    const char *ldapUri = "ldap://ldap.technikum-wien.at:389";
    const int ldapVersion = LDAP_VERSION3;

    // setup LDAP connection
    LDAP *ldapHandle;

    int rc = ldap_initialize(&ldapHandle, ldapUri);

    // init
    if (rc != LDAP_SUCCESS)
    {
        fprintf(stderr, "ldap_init failed\n");
        return EXIT_FAILURE;
    }

    printf("connected to LDAP server %s\n", ldapUri);

    // set verison options
    rc = ldap_set_option(ldapHandle, LDAP_OPT_PROTOCOL_VERSION, &ldapVersion);
    if (rc != LDAP_OPT_SUCCESS)
    {
        std::cerr << "[LDAP] VERSION FAILED: " << ldap_err2string(rc) << std::endl;
        ldap_unbind_ext_s(ldapHandle, NULL, NULL);
        return false;
    }

    // start TLS
    rc = ldap_start_tls_s(ldapHandle, NULL, NULL);
    if (rc != LDAP_SUCCESS)
    {
        std::cerr << "[LDAP] TLS FAILED: " << ldap_err2string(rc) << std::endl;
        ldap_unbind_ext_s(ldapHandle, NULL, NULL);
        return false;
    }

    // build DN
    std::string userDN = "uid=" + username + ",ou=people,dc=technikum-wien,dc=at";

    BerValue bindCredentials;
    bindCredentials.bv_val = (char *)password.c_str();
    bindCredentials.bv_len = password.length();

    berval *servercredp; // server's credentials

    // bind
    rc = ldap_sasl_bind_s(
        ldapHandle,
        userDN.c_str(),
        LDAP_SASL_SIMPLE,
        &bindCredentials,
        NULL,
        NULL,
        &servercredp);
    ldap_unbind_ext_s(ldapHandle, NULL, NULL);

    if (rc == LDAP_SUCCESS)
    {
        std::cout << "LDAP BIND SUCCESS" << std::endl;
        return true;
    }

    std::cout << "LDAP BIND FAILED" << std::endl;
    return false;
}