#include "file_dialog.h"

#import <AppKit/AppKit.h>

bool FileDialog::OpenFolder(std::string &path)
{
    path.clear();
    @autoreleasepool
    {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseDirectories = YES;
        panel.canChooseFiles = NO;
        panel.allowsMultipleSelection = NO;
        panel.canCreateDirectories = NO;
        panel.resolvesAliases = YES;
        panel.title = @"Select PDF Folder";

        if ([panel runModal] != NSModalResponseOK)
            return true;
        const char *chosen = panel.URL.path.fileSystemRepresentation;
        if (chosen)
            path = chosen;
        return chosen != nullptr;
    }
}
