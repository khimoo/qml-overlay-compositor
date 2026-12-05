// SPDX-License-Identifier: GPL-3.0-or-later
#include "datacontrolmanagerv1.h"

#include <QMimeData>
#include <QSocketNotifier>
#include <QWaylandCompositor>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <functional>
#include <pthread.h>
#include <unistd.h>

namespace {
constexpr int kProtocolVersion = 1;

std::shared_ptr<const QMimeData> copyMimeData(const QMimeData &source)
{
    auto copy = std::make_shared<QMimeData>();
    for (const QString &format : source.formats())
        copy->setData(format, source.data(format));
    return copy;
}

// These events are also sent outside Wayland dispatch (pipe callbacks, outer clipboard changes).
// QWaylandCompositor flushes only after dispatching and before the event loop blocks, and a busy
// loop (or QTest::qWait) may not block for a long time.
void flushClient(wl_client *client)
{
    wl_client_flush(client);
}

// A reader that closed its end of the pipe would otherwise end the compositor with SIGPIPE.
// Ignoring SIGPIPE process-wide is not an option: child processes inherit the disposition.
ssize_t writeWithoutSigpipe(int fd, const char *data, size_t size)
{
    sigset_t pipeSignal;
    sigset_t previous;
    sigemptyset(&pipeSignal);
    sigaddset(&pipeSignal, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipeSignal, &previous);
    const ssize_t written = ::write(fd, data, size);
    const int error = errno;
    if (written < 0 && error == EPIPE && !sigismember(&previous, SIGPIPE)) {
        const timespec now{};
        sigtimedwait(&pipeSignal, nullptr, &now);
    }
    pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    errno = error;
    return written;
}

// Reads a pipe to its end without blocking the compositor, then deletes itself.
class PipeReader : public QObject
{
public:
    PipeReader(int fd, std::function<void(const QByteArray &)> done, QObject *parent)
        : QObject(parent)
        , m_fd(fd)
        , m_done(std::move(done))
        , m_notifier(fd, QSocketNotifier::Read)
    {
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
        connect(&m_notifier, &QSocketNotifier::activated, this, &PipeReader::read);
    }
    ~PipeReader() override { ::close(m_fd); }

private:
    void read()
    {
        char buffer[4096];
        for (;;) {
            const ssize_t n = ::read(m_fd, buffer, sizeof buffer);
            if (n > 0) {
                m_data.append(buffer, n);
            } else if (n < 0 && errno == EINTR) {
                continue;
            } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                return;
            } else {
                break;
            }
        }
        m_notifier.setEnabled(false);
        deleteLater();
        m_done(m_data);
    }

    int m_fd;
    std::function<void(const QByteArray &)> m_done;
    QSocketNotifier m_notifier;
    QByteArray m_data;
};

// Writes data into a pipe without blocking the compositor, then closes it and deletes itself.
class PipeWriter : public QObject
{
public:
    PipeWriter(int fd, QByteArray data, QObject *parent)
        : QObject(parent)
        , m_fd(fd)
        , m_data(std::move(data))
        , m_notifier(fd, QSocketNotifier::Write)
    {
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
        connect(&m_notifier, &QSocketNotifier::activated, this, &PipeWriter::write);
        write();
    }
    ~PipeWriter() override { ::close(m_fd); }

private:
    void write()
    {
        while (m_written < m_data.size()) {
            const ssize_t n = writeWithoutSigpipe(m_fd, m_data.constData() + m_written, size_t(m_data.size() - m_written));
            if (n > 0)
                m_written += n;
            else if (n < 0 && errno == EINTR)
                continue;
            else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                return;
            else
                break;
        }
        m_notifier.setEnabled(false);
        deleteLater();
    }

    int m_fd;
    QByteArray m_data;
    qsizetype m_written = 0;
    QSocketNotifier m_notifier;
};

// A selection offered to one device; keeps the data of the selection it was made for.
class DataControlOfferV1 : public QtWaylandServer::zwlr_data_control_offer_v1
{
public:
    DataControlOfferV1(QObject *transfers, wl_client *client, int version, std::shared_ptr<const QMimeData> data)
        : zwlr_data_control_offer_v1(client, 0, version)
        , m_transfers(transfers)
        , m_data(std::move(data))
    {
    }

protected:
    void zwlr_data_control_offer_v1_receive(Resource *, const QString &mime_type, int32_t fd) override
    {
        if (m_transfers && m_data->hasFormat(mime_type))
            new PipeWriter(fd, m_data->data(mime_type), m_transfers);
        else
            ::close(fd);
    }
    void zwlr_data_control_offer_v1_destroy(Resource *resource) override { wl_resource_destroy(resource->handle); }
    void zwlr_data_control_offer_v1_destroy_resource(Resource *) override { delete this; }

private:
    QPointer<QObject> m_transfers;
    std::shared_ptr<const QMimeData> m_data;
};
} // namespace

DataControlSourceV1::DataControlSourceV1(DataControlManagerV1 *manager, wl_client *client, uint32_t id, int version)
    : zwlr_data_control_source_v1(client, int(id), version)
    , m_manager(manager)
{
}

bool DataControlSourceV1::claim()
{
    if (m_claimed)
        return false;
    m_claimed = true;
    return true;
}

void DataControlSourceV1::startReading()
{
    m_data = std::make_unique<QMimeData>();
    m_read = 0;
    readNext();
}

void DataControlSourceV1::readNext()
{
    if (m_cancelled)
        return;
    if (m_read == m_mimeTypes.size()) {
        if (m_manager)
            m_manager->sourceRead(this, *m_data);
        return;
    }
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) == -1) {
        qWarning("data control: cannot create a pipe");
        cancel();
        return;
    }
    const QString mimeType = m_mimeTypes.at(m_read);
    send_send(mimeType, fds[1]);
    ::close(fds[1]);
    flushClient(resource()->client());
    new PipeReader(fds[0], [this, mimeType](const QByteArray &data) {
        m_data->setData(mimeType, data);
        ++m_read;
        readNext();
    }, this);
}

void DataControlSourceV1::cancel()
{
    if (m_cancelled)
        return;
    m_cancelled = true;
    // Stop reading: the client may exit as soon as it sees the event.
    for (QObject *reader : findChildren<QObject *>(Qt::FindDirectChildrenOnly))
        reader->deleteLater();
    send_cancelled();
    flushClient(resource()->client());
}

void DataControlSourceV1::zwlr_data_control_source_v1_offer(Resource *resource, const QString &mime_type)
{
    if (m_claimed) {
        wl_resource_post_error(resource->handle, error_invalid_offer, "offer after the source was used");
        return;
    }
    if (!m_mimeTypes.contains(mime_type))
        m_mimeTypes << mime_type;
}

void DataControlSourceV1::zwlr_data_control_source_v1_destroy(Resource *resource)
{
    wl_resource_destroy(resource->handle);
}

void DataControlSourceV1::zwlr_data_control_source_v1_destroy_resource(Resource *)
{
    delete this;
}

DataControlDeviceV1::DataControlDeviceV1(DataControlManagerV1 *manager, wl_client *client, uint32_t id, int version)
    : zwlr_data_control_device_v1(client, int(id), version)
    , m_manager(manager)
{
}

void DataControlDeviceV1::sendSelection(const std::shared_ptr<const QMimeData> &data)
{
    if (!data) {
        send_selection(nullptr);
        flushClient(resource()->client());
        return;
    }
    auto *offer = new DataControlOfferV1(m_manager, resource()->client(), resource()->version(), data);
    send_data_offer(offer->resource()->handle);
    for (const QString &format : data->formats())
        offer->send_offer(format);
    send_selection(offer->resource()->handle);
    flushClient(resource()->client());
}

void DataControlDeviceV1::zwlr_data_control_device_v1_set_selection(Resource *resource, struct ::wl_resource *source)
{
    if (!source) {
        // QtWayland has no API to clear the seat's selection; the current one stays.
        if (m_manager)
            m_manager->setSourceSelection(nullptr);
        return;
    }
    auto *dataSource = static_cast<DataControlSourceV1 *>(
        QtWaylandServer::zwlr_data_control_source_v1::Resource::fromResource(source)->object());
    if (!dataSource->claim()) {
        wl_resource_post_error(resource->handle, error_used_source, "source was already used");
        return;
    }
    if (m_manager)
        m_manager->setSourceSelection(dataSource);
    else
        dataSource->cancel();
}

void DataControlDeviceV1::zwlr_data_control_device_v1_destroy(Resource *resource)
{
    wl_resource_destroy(resource->handle);
}

void DataControlDeviceV1::zwlr_data_control_device_v1_destroy_resource(Resource *)
{
    if (m_manager)
        m_manager->forget(this);
    delete this;
}

DataControlManagerV1::DataControlManagerV1(QWaylandCompositor *compositor)
    : QWaylandCompositorExtensionTemplate<DataControlManagerV1>(compositor)
{
}

void DataControlManagerV1::initialize()
{
    QWaylandCompositorExtensionTemplate::initialize();
    auto *compositor = static_cast<QWaylandCompositor *>(extensionContainer());
    init(compositor->display(), kProtocolVersion);
}

void DataControlManagerV1::setSelection(const QMimeData &data)
{
    // A newer selection wins over a data-control source that is still being read.
    if (m_reading)
        m_reading->cancel();
    if (m_owner)
        m_owner->cancel();
    m_selection = copyMimeData(data);
    for (DataControlDeviceV1 *device : std::as_const(m_devices))
        device->sendSelection(m_selection);
}

void DataControlManagerV1::setSourceSelection(DataControlSourceV1 *source)
{
    if (m_reading)
        m_reading->cancel();
    m_reading = source;
    if (source)
        source->startReading();
}

void DataControlManagerV1::sourceRead(DataControlSourceV1 *source, const QMimeData &data)
{
    m_reading.clear();
    if (data.formats().isEmpty()) {
        source->cancel();
        return;
    }
    // Replacing the selection calls setSelection(), which cancels the previous owner.
    emit selectionReceived(data);
    m_owner = source;
}

void DataControlManagerV1::zwlr_data_control_manager_v1_create_data_source(Resource *resource, uint32_t id)
{
    new DataControlSourceV1(this, resource->client(), id, resource->version());
}

void DataControlManagerV1::zwlr_data_control_manager_v1_get_data_device(Resource *resource, uint32_t id,
                                                                        struct ::wl_resource *)
{
    // The overlay has a single seat.
    auto *device = new DataControlDeviceV1(this, resource->client(), id, resource->version());
    m_devices.append(device);
    device->sendSelection(m_selection);
}

void DataControlManagerV1::zwlr_data_control_manager_v1_destroy(Resource *resource)
{
    wl_resource_destroy(resource->handle);
}
