// SPDX-License-Identifier: LGPL-3.0-or-later
// MSFS only runs on Windows; the tests bring their own transport.
#include "connection.h"

namespace spyglass::msfs::client {

std::unique_ptr<Transport> openPipe() { return nullptr; }

}  // namespace spyglass::msfs::client
