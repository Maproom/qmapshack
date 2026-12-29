# The workspace is your desk

Think of the workspace as your desk, and of files and databases as the cabinet next to it. You take a project out of the
cabinet, work on it at your desk, and put it back when you're done.

```{image} ../images/workspace/workspace-desk.svg
:width: 100%
```

```{index} single: Workspace; how it works
```

```{index} single: Project; load and save
```

## Loading and saving

A *project* is a collection of tracks, waypoints, routes and areas. When you load one, QMapShack puts a copy of it into the
**Workspace** panel. This copy is what you see on the map and what you edit. The original in the file or database doesn't
change until you save the project.

As long as a project has unsaved changes, its row in the **Workspace** panel shows a save button.

QMapShack can't write every format it can read. If you change a `.fit` recording, for example, you have to save it as a new
file in a different format, such as `.gpx`.

```{index} single: Unsaved changes
```

## Quitting without saving

You can quit QMapShack at any time. The next time you start it, your projects are back in the workspace, including your
unsaved changes.

However, these changes exist only in the workspace. To get them into your file or database, you have to save the project.
QMapShack doesn't remind you to do so when you quit.

If you'd rather not think about saving, right-click the project and click **Autom. Save**. From then on, QMapShack saves
every change to this project right away.

```{index} single: Database; or file
```

## Choosing between a file and a database

A file holds a single project. It is the best choice for a tour you want to share with others.

A database holds as many projects as you like, sorted into folders. Use it for your own collection.

You can even keep the same track in several projects. The database stores it only once, so a change you save also reaches
the other projects the next time you load them.

If your database is on a USB drive or a server, save your changes before you quit. If QMapShack can't reach the database at
the next start, unsaved changes to its projects are lost.

```{index} single: Deleting; what happens
```

## Closing and deleting

Closing a project only removes it from the workspace. Your file or database keeps it. If there are unsaved changes,
QMapShack asks whether you want to save them first.

What happens when you delete a track depends on where you delete it:

| Where you delete the track | What happens |
|---|---|
| In the workspace, in a project from a file | The track is removed from the file the next time you save the project. |
| In the workspace, in a project from a database | The track only disappears from the workspace. The database keeps the version you last saved. |
| In the **Database** panel | The track is removed from this project. If it isn't in any other project, it moves to **Lost & Found**. |

To get a track back, load **Lost & Found** into the workspace. Copy the track to a project from the same database and save
that project. A track is gone for good only when you delete it from **Lost & Found**, too.

The same applies to waypoints, routes and areas.

## Related pages

- [Loading a GPX file](quickstart-load-file.md)
- [Saving your work](quickstart-save.md)
- [Databases](quickstart-database.md)
