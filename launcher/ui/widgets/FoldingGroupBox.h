// SPDX-License-Identifier: GPL-3.0-only

#pragma once

class QWidget;

/// Shrinks every checkable group box below @p root to its title for as long as it is switched off, as nothing inside of it can be
/// used then. Has to be called once they are set up.
void foldUncheckedGroups(QWidget* root);
