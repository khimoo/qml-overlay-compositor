// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPointer>
#include <QStringList>
#include <QWaylandCompositorExtensionTemplate>
#include <memory>

#include "qwayland-server-wlr-data-control-unstable-v1.h"

class QMimeData;
class QWaylandCompositor;
class DataControlManagerV1;

// One zwlr_data_control_source_v1. Once it is set as the selection, every offered type is read
// from the client, so the data outlives the client like any retained selection.
class DataControlSourceV1 : public QObject, public QtWaylandServer::zwlr_data_control_source_v1
{
public:
    DataControlSourceV1(DataControlManagerV1 *manager, wl_client *client, uint32_t id, int version);

    // False when it was set as a selection before; a source can be used only once.
    bool claim();
    void startReading();
    void cancel();

protected:
    void zwlr_data_control_source_v1_offer(Resource *resource, const QString &mime_type) override;
    void zwlr_data_control_source_v1_destroy(Resource *resource) override;
    void zwlr_data_control_source_v1_destroy_resource(Resource *) override;

private:
    void readNext();

    QPointer<DataControlManagerV1> m_manager;
    QStringList m_mimeTypes;
    bool m_claimed = false;
    bool m_cancelled = false;
    std::unique_ptr<QMimeData> m_data;
    qsizetype m_read = 0;
};

// One zwlr_data_control_device_v1: tells its client about every selection.
class DataControlDeviceV1 : public QtWaylandServer::zwlr_data_control_device_v1
{
public:
    DataControlDeviceV1(DataControlManagerV1 *manager, wl_client *client, uint32_t id, int version);

    // `data` null means no selection.
    void sendSelection(const std::shared_ptr<const QMimeData> &data);

protected:
    void zwlr_data_control_device_v1_set_selection(Resource *resource, struct ::wl_resource *source) override;
    void zwlr_data_control_device_v1_destroy(Resource *resource) override;
    void zwlr_data_control_device_v1_destroy_resource(Resource *) override;

private:
    QPointer<DataControlManagerV1> m_manager;
};

// zwlr_data_control_manager_v1 global. Lets clipboard tools (wl-copy, wl-paste, clipboard
// managers) use the selection without a focused surface, so they never map a window.
// It shares one selection with wl_data_device: the compositor calls setSelection() for every
// selection the seat takes, and a data-control selection comes back as selectionReceived().
class DataControlManagerV1 : public QWaylandCompositorExtensionTemplate<DataControlManagerV1>,
                             public QtWaylandServer::zwlr_data_control_manager_v1
{
    Q_OBJECT
public:
    explicit DataControlManagerV1(QWaylandCompositor *compositor);

    void initialize() override;

    void setSelection(const QMimeData &data);

    void setSourceSelection(DataControlSourceV1 *source);
    void sourceRead(DataControlSourceV1 *source, const QMimeData &data);
    void forget(DataControlDeviceV1 *device) { m_devices.removeOne(device); }

signals:
    // A client set the selection and all its data has been read.
    void selectionReceived(const QMimeData &data);

protected:
    void zwlr_data_control_manager_v1_create_data_source(Resource *resource, uint32_t id) override;
    void zwlr_data_control_manager_v1_get_data_device(Resource *resource, uint32_t id, struct ::wl_resource *seat) override;
    void zwlr_data_control_manager_v1_destroy(Resource *resource) override;

private:
    QList<DataControlDeviceV1 *> m_devices;
    // Set as the selection; its data is still being read.
    QPointer<DataControlSourceV1> m_reading;
    // Its data is the current selection. Cancelled when another selection replaces it.
    QPointer<DataControlSourceV1> m_owner;
    std::shared_ptr<const QMimeData> m_selection;
};
