#pragma once
#include <libssh/libssh.h>
#include <libssh/server.h>
#include <qobject.h>
#include <qtmetamacros.h>
#include <QThread>

// Create RSA host key with: ssh-keygen -t ed25519 -f ssh_host_ed25519_key
// Place resulting two files in lib/

namespace DC_SSH
{

  class SSH : public QObject
  {
    Q_OBJECT
  public:
    explicit SSH(QObject *parent = nullptr);
    void setup(void);
    int poll(void);
    void close(void);
    ~SSH();

  signals:

  public slots:
    void run(void);

  private:
    ssh_bind sshbind = {};
    ssh_session sshsession = {};
    char *data = {};
  };
}