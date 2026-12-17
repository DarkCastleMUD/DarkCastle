#include <libssh/libssh.h>
#include <libssh/server.h>
#include <libssh/callbacks.h>
#include <limits.h>
#include <qobject.h>
#include <unistd.h>

#include "DC/SSH.h"
#include "DC/DC.h"

namespace DC_SSH
{

  SSH::SSH(QObject *parent) : QObject(parent)
  {
    setup();
  }

  void SSH::setup(void)
  {

    if (QDir::current().dirName() != u"lib"_s)
    {
      QDir::current().cdUp();
      QDir::current().cd(u"lib"_s);
    }
    qDebug("cwd is %s", qPrintable(QDir::currentPath()));

    // ssh_init();
    sshbind = ssh_bind_new();

    bool process_config = false;
    if (auto rc = ssh_bind_options_set(sshbind, ssh_bind_options_e::SSH_BIND_OPTIONS_PROCESS_CONFIG, &process_config) < 0)
    {
      logf(0, DC::LogChannel::LOG_BUG, "ssh_bind_options_set SSH_BIND_OPTIONS_BINDPORT returned %d", rc);
    }

    auto loglevel = SSH_LOG_TRACE;
    if (auto rc = ssh_bind_options_set(sshbind, ssh_bind_options_e::SSH_BIND_OPTIONS_LOG_VERBOSITY, &loglevel) < 0)
    {
      logf(0, DC::LogChannel::LOG_BUG, "ssh_bind_options_set SSH_BIND_OPTIONS_BINDPORT returned %d", rc);
    }

    const char hostkeyfilename[] = "ssh_host_ed25519_key";
    if (auto rc = ssh_bind_options_set(sshbind, ssh_bind_options_e::SSH_BIND_OPTIONS_HOSTKEY, &hostkeyfilename) < 0)
    {
      logf(0, DC::LogChannel::LOG_BUG, "ssh_bind_options_set SSH_BIND_OPTIONS_BINDPORT returned %d", rc);
    }

    // unsigned int bindport = 6922;
    // if (auto rc = ssh_bind_options_set(sshbind, ssh_bind_options_e::SSH_BIND_OPTIONS_BINDPORT, &bindport) < 0)
    //{
    //   logf(0, DC::LogChannel::LOG_BUG, "ssh_bind_options_set SSH_BIND_OPTIONS_BINDPORT returned %d", rc);
    // }

    // ssh_bind_set_blocking(sshbind, false);
    //
    // if (auto rc = ssh_bind_listen(sshbind) < 0)
    //{
    //  logf(0, DC::LogChannel::LOG_BUG, "ssh_bind_listen returned %d", rc);
    //}
  }

  int SSH::poll(void)
  {
    sshsession = ssh_new();
    auto rc = ssh_bind_accept(sshbind, sshsession);
    return rc;
  }

  void SSH::close(void)
  {
    if (sshsession)
    {
      ssh_disconnect(sshsession);
      ssh_free(sshsession);
    }

    if (sshbind)
    {
      ssh_bind_free(sshbind);
    }
  }

  void SSH::run(void)
  {
  }

  SSH::~SSH()
  {
    delete data;
  }
}