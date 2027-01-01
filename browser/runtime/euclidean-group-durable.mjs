// SPDX-License-Identifier: GPL-3.0-only
import {ProjectJournal} from './project-journal.mjs';
import {IMAGE_KEY} from './project-image.mjs';
import {canonicalMigratingGroupPending,createMigratingGroupClient} from './euclidean-group-migration.mjs';
import {EuclideanPendingJournal,DurableEuclideanClient} from './euclidean-pending-journal.mjs';
export const GROUP_JOURNAL_NAMESPACE=IMAGE_KEY+':euclidean-group-apply-v1';
export const canonicalGroupPending=canonicalMigratingGroupPending;
export function createDurableEuclideanGroupClient({session,allowed}){return new DurableEuclideanClient({session,allowed,createClient:createMigratingGroupClient,canonicalize:canonicalGroupPending,journal:new EuclideanPendingJournal({journal:new ProjectJournal({namespace:GROUP_JOURNAL_NAMESPACE}),canonicalize:canonicalGroupPending})});}
