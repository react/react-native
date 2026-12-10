/**
 * Bluesky home feed (Android phone layout), rebuilt in one file with plain
 * `react-native` and static data. No other packages.
 *
 * Use: copy this file into any React Native app and render
 * <BlueskyFeedRepro />  so that it fills the screen.
 *
 * What is the same as Bluesky (bluesky-social/social-app, Dec 2026):
 * - The FlatList props (PostFeed.tsx and util/List.tsx).
 * - The component tree of each post: the same components, memo boundaries,
 *   contexts, Pressables, host views, styles and text.
 * - The feed mix: reposts, reply threads, images, link cards and quotes.
 *
 * What is different:
 * - Plain RN Image instead of expo-image. Images come from picsum.photos.
 * - Icons are one View each. Bluesky uses one native font-glyph view.
 * - Plain Animated.View instead of Reanimated.
 * - Bluesky calls many hooks that this file does not copy (react-query,
 *   lingui, moderation, analytics). HIDDEN_HOOK_COST_US stands in for them.
 */

import * as React from 'react';
import {
  createContext,
  forwardRef,
  memo,
  useCallback,
  useContext,
  useMemo,
  useRef,
  useState,
} from 'react';
import {
  Animated,
  Dimensions,
  Image,
  Platform,
  Pressable,
  RefreshControl,
  StyleSheet,
  Text,
  View,
} from 'react-native';

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

const ITEM_COUNT = 1000; // feed rows
const SHOW_IMAGES = true; // false: grey boxes, no network
// Busy time per post render, in microseconds, for the Bluesky hooks that this
// file does not copy. 0 turns it off.
const HIDDEN_HOOK_COST_US = 0;

const IS_IOS = Platform.OS === 'ios';

// PostFeed.tsx and util/List.tsx
const FEED_LIST_PROPS = {
  windowSize: 9,
  maxToRenderPerBatch: IS_IOS ? 5 : 1,
  updateCellsBatchingPeriod: 40,
  removeClippedSubviews: true,
  onEndReachedThreshold: 2,
  scrollEventThrottle: 1,
  showsVerticalScrollIndicator: true,
};

// ---------------------------------------------------------------------------
// Theme (alf light theme)
// ---------------------------------------------------------------------------

const palette = {
  white: '#FFFFFF',
  black: '#000000',
  contrast_25: '#F9FAFB',
  contrast_50: '#EFF2F6',
  contrast_100: '#DCE2EA',
  contrast_400: '#8798B0',
  contrast_500: '#667B99',
  contrast_700: '#405168',
  primary_500: '#006AFF',
  pink: '#EC4899',
  green: '#20BC07',
};

const a = {
  flex_1: {flex: 1},
  flex_row: {flexDirection: 'row'},
  flex_shrink: {flexShrink: 1},
  align_center: {alignItems: 'center'},
  align_start: {alignItems: 'flex-start'},
  align_end: {alignItems: 'flex-end'},
  justify_center: {justifyContent: 'center'},
  justify_between: {justifyContent: 'space-between'},
  justify_end: {justifyContent: 'flex-end'},
  self_center: {alignSelf: 'center'},
  gap_2xs: {gap: 2},
  gap_xs: {gap: 4},
  gap_sm: {gap: 8},
  gap_md: {gap: 12},
  pt_2xs: {paddingTop: 2},
  pt_sm: {paddingTop: 8},
  pb_xs: {paddingBottom: 4},
  pl_xs: {paddingLeft: 4},
  mb_2xs: {marginBottom: 2},
  mt_sm: {marginTop: 8},
  px_md: {paddingHorizontal: 12},
  p_md: {padding: 12},
  rounded_sm: {borderRadius: 8},
  rounded_md: {borderRadius: 12},
  rounded_full: {borderRadius: 999},
  overflow_hidden: {overflow: 'hidden'},
  border: {borderWidth: StyleSheet.hairlineWidth},
  border_t: {borderTopWidth: StyleSheet.hairlineWidth},
  z_20: {zIndex: 20},
  text_xs: {fontSize: 11.3, lineHeight: 15},
  text_sm: {fontSize: 13.1, lineHeight: 17},
  text_md: {fontSize: 15, lineHeight: 20},
  leading_tight_md: {lineHeight: 17},
  font_medium: {fontWeight: '500'},
  font_semi_bold: {fontWeight: '600'},
  font_bold: {fontWeight: '700'},
  text_right: {textAlign: 'right'},
  bg_transparent: {backgroundColor: 'transparent'},
  pointer_events_none: {pointerEvents: 'none'},
};

const theme = {
  name: 'light',
  palette,
  atoms: {
    text: {color: palette.black},
    text_contrast_medium: {color: palette.contrast_700},
    text_contrast_high: {color: palette.contrast_700},
    bg: {backgroundColor: palette.white},
    bg_contrast_25: {backgroundColor: palette.contrast_25},
    bg_contrast_50: {backgroundColor: palette.contrast_50},
    border_contrast_low: {borderColor: palette.contrast_100},
  },
};

const ThemeContext = createContext(theme);
const useTheme = () => useContext(ThemeContext);

// ---------------------------------------------------------------------------
// Static data
// ---------------------------------------------------------------------------

function mulberry32(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = s;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const WORDS = (
  'the a of to and in is it you that he was for on are with as his they be at ' +
  'one have this from or had by hot word but what some we can out other were ' +
  'all there when up use your how said an each she which do their time if will ' +
  'way about many then them write would like so these her long make thing see ' +
  'him two has look more day could go come did number sound no most people my ' +
  'over know water than call first who may down side been now find any new ' +
  'work part take get place made live where after back little only round man ' +
  'year came show every good me give our under name very through just form ' +
  'sentence great think say help low line differ turn cause much mean before ' +
  'move right boy old too same tell does set three want air well also play ' +
  'small end put home read hand port large spell add even land here must big ' +
  'high such follow act why ask men change went light kind off need house ' +
  'picture try us again animal point mother world near build self earth father'
).split(' ');

const DOMAINS = [
  'nytimes.com',
  'theverge.com',
  'github.com',
  'bbc.co.uk',
  'arstechnica.com',
  'substack.com',
  'wikipedia.org',
  'washingtonpost.com',
];

function buildFeed(count) {
  const rand = mulberry32(42);
  const int = (lo, hi) => lo + Math.floor(rand() * (hi - lo + 1));
  const pick = arr => arr[Math.floor(rand() * arr.length)];
  const now = Date.now();

  const authors = [];
  for (let i = 0; i < 150; i++) {
    const first = pick(WORDS);
    const last = pick(WORDS);
    const handle = `${first}${last}${i}.bsky.social`;
    authors.push({
      did: `did:plc:author${i}`,
      handle,
      displayName:
        rand() < 0.9
          ? `${first[0].toUpperCase()}${first.slice(1)} ${last[0].toUpperCase()}${last.slice(1)}`
          : '',
      avatar: `https://picsum.photos/seed/avatar${i}/96/96`,
      verified: rand() < 0.05,
    });
  }

  const sentence = n => {
    const w = [];
    for (let i = 0; i < n; i++) w.push(pick(WORDS));
    const s = w.join(' ');
    return s[0].toUpperCase() + s.slice(1);
  };

  const makeText = () => {
    const facets = [];
    let text = '';
    const paragraphs = rand() < 0.25 ? int(2, 4) : 1;
    for (let p = 0; p < paragraphs; p++) {
      if (p > 0) text += '\n\n';
      const sentences = int(1, 3);
      for (let s = 0; s < sentences; s++) {
        if (s > 0) text += ' ';
        text += sentence(int(3, 18)) + (rand() < 0.2 ? '?' : '.');
        const r = rand();
        if (r < 0.08) {
          const handle = '@' + pick(authors).handle;
          facets.push({type: 'mention', start: text.length + 1, end: text.length + 1 + handle.length});
          text += ' ' + handle;
        } else if (r < 0.14) {
          const url = `https://${pick(DOMAINS)}/${pick(WORDS)}/${pick(WORDS)}-${int(100, 999)}`;
          facets.push({type: 'link', start: text.length + 1, end: text.length + 1 + url.length, uri: url});
          text += ' ' + url;
        } else if (r < 0.2) {
          const tag = '#' + pick(WORDS) + pick(WORDS);
          facets.push({type: 'tag', start: text.length + 1, end: text.length + 1 + tag.length});
          text += ' ' + tag;
        }
      }
    }
    return {text, facets};
  };

  const makeImages = n => {
    const images = [];
    for (let i = 0; i < n; i++) {
      const aspect = pick([1, 1, 4 / 3, 3 / 4, 16 / 9, 9 / 16, 3 / 2]);
      const w = 800;
      const h = Math.round(w / aspect);
      const seed = int(1, 100000);
      images.push({
        thumb: `https://picsum.photos/seed/img${seed}/${w}/${h}`,
        aspectRatio: {width: w, height: h},
        alt: rand() < 0.3 ? sentence(int(3, 8)) : '',
      });
    }
    return {type: 'images', images};
  };

  const makeExternal = () => {
    const domain = pick(DOMAINS);
    return {
      type: 'external',
      external: {
        uri: `https://${domain}/${pick(WORDS)}/${int(1000, 9999)}`,
        title: sentence(int(4, 14)),
        description: rand() < 0.85 ? sentence(int(8, 30)) + '.' : '',
        thumb: rand() < 0.8 ? `https://picsum.photos/seed/card${int(1, 100000)}/1200/630` : undefined,
      },
    };
  };

  const count3 = () => {
    const r = rand();
    if (r < 0.3) return 0;
    return Math.floor(Math.exp(rand() * (r < 0.9 ? 5 : 10)));
  };

  let postId = 0;
  const makePost = ({allowQuote = true} = {}) => {
    const author = pick(authors);
    let embed;
    const r = rand();
    if (r < 0.28) embed = makeImages(1);
    else if (r < 0.38) embed = makeImages(int(2, 4));
    else if (r < 0.48) embed = makeExternal();
    else if (allowQuote && r < 0.56) embed = {type: 'record', record: makePost({allowQuote: false})};
    else if (allowQuote && r < 0.59)
      embed = {
        type: 'recordWithMedia',
        media: makeImages(int(1, 2)),
        record: makePost({allowQuote: false}),
      };
    const {text, facets} =
      embed && embed.type === 'images' && rand() < 0.15 ? {text: '', facets: []} : makeText();
    const id = postId++;
    return {
      uri: `at://${author.did}/app.bsky.feed.post/${id}`,
      cid: `cid${id}`,
      author,
      text,
      facets,
      embed,
      indexedAt: new Date(now - Math.floor(rand() * 2 * 86400e3)).toISOString(),
      editedAt: rand() < 0.02 ? new Date(now).toISOString() : undefined,
      replyCount: count3(),
      repostCount: count3(),
      quoteCount: rand() < 0.2 ? int(1, 20) : 0,
      likeCount: count3() * 3,
      viewer: {like: rand() < 0.06 ? 'like' : undefined, bookmarked: rand() < 0.03},
    };
  };

  const rows = [{type: 'composerPrompt', key: 'composerPrompt'}];
  let slice = 0;
  while (rows.length < count) {
    const r = rand();
    const sliceKey = `slice${slice++}`;
    if (r < 0.62) {
      // One post.
      rows.push({type: 'sliceItem', key: sliceKey, items: [makePost()], index: 0, showReplyTo: false});
    } else if (r < 0.8) {
      // Repost.
      rows.push({
        type: 'sliceItem',
        key: sliceKey,
        items: [makePost()],
        index: 0,
        reason: {type: 'repost', by: pick(authors)},
        showReplyTo: false,
      });
    } else if (r < 0.88) {
      // Reply with "Replied to" line.
      const post = makePost();
      rows.push({
        type: 'sliceItem',
        key: sliceKey,
        items: [post],
        index: 0,
        parentAuthor: pick(authors),
        showReplyTo: true,
      });
    } else {
      // Thread: root, then 1 or 2 replies, each in its own row.
      const items = [makePost(), makePost()];
      if (rand() < 0.35) items.push(makePost());
      const full = items.length === 3 && rand() < 0.5;
      items.forEach((_, i) => {
        if (full && i === 1) {
          rows.push({type: 'sliceViewFullThread', key: `${sliceKey}-full`});
        }
        rows.push({
          type: 'sliceItem',
          key: `${sliceKey}-${i}`,
          items,
          index: i,
          showReplyTo: false,
        });
      });
    }
  }
  return rows.slice(0, count);
}

const FEED = buildFeed(ITEM_COUNT);

// ---------------------------------------------------------------------------
// Utils: numbers, dates, busy work
// ---------------------------------------------------------------------------

const formatterCache = new Map();
function getNumberFormat(options) {
  const key = JSON.stringify(options);
  let f = formatterCache.get(key);
  if (f == null) {
    try {
      f = new Intl.NumberFormat('en', options);
    } catch {
      f = {format: n => String(n)};
    }
    formatterCache.set(key, f);
  }
  return f;
}

function formatPostStatCount(n) {
  return getNumberFormat({
    notation: 'compact',
    maximumFractionDigits: n >= 10000 ? 0 : 1,
    roundingMode: 'trunc',
  }).format(n);
}

const dateFormatCache = new Map();
function niceDate(date) {
  const key = 'long';
  let f = dateFormatCache.get(key);
  if (f == null) {
    try {
      f = new Intl.DateTimeFormat('en', {dateStyle: 'long', timeStyle: 'short'});
    } catch {
      f = {format: d => d.toString()};
    }
    dateFormatCache.set(key, f);
  }
  return f.format(new Date(date));
}

function ago(date, now) {
  const diff = Math.max(0, now - new Date(date).getTime()) / 1000;
  if (diff < 5) return 'now';
  if (diff < 60) return `${Math.floor(diff)}s`;
  if (diff < 3600) return `${Math.floor(diff / 60)}m`;
  if (diff < 86400) return `${Math.floor(diff / 3600)}h`;
  if (diff < 86400 * 30) return `${Math.floor(diff / 86400)}d`;
  return `${Math.floor(diff / (86400 * 30))}mo`;
}

const now = () =>
  typeof performance !== 'undefined' && performance.now ? performance.now() : Date.now();

function burn(us) {
  if (us <= 0) return;
  const end = now() + us / 1000;
  while (now() < end) {
    // busy
  }
}

function useHiddenHookCost() {
  burn(HIDDEN_HOOK_COST_US);
}

const noop = () => {};

// One app-wide minute tick (state/shell/tick-every-minute.tsx).
const TickContext = createContext(Date.now());

// ---------------------------------------------------------------------------
// Primitives: icons, Button, Link
// ---------------------------------------------------------------------------

// Bluesky renders each icon as one native glyph view.
const Icon = memo(function Icon({size = 18, color = palette.contrast_500, style}) {
  return (
    <View
      style={[
        {
          width: size,
          height: size,
          borderRadius: size / 4,
          borderWidth: 1.5,
          borderColor: color,
        },
        style,
      ]}
    />
  );
});

const ButtonContext = createContext(null);

function buttonStyles(t, variant, color, shape) {
  const baseStyles = [];
  const hoverStyles = [];
  if (color === 'secondary') {
    if (variant === 'solid') {
      baseStyles.push(t.atoms.bg_contrast_50);
      hoverStyles.push(t.atoms.bg_contrast_25);
    } else if (variant === 'ghost') {
      baseStyles.push(t.atoms.bg);
      hoverStyles.push(t.atoms.bg_contrast_50, t.atoms.bg_contrast_25);
    }
  } else if (color === 'primary' && variant === 'solid') {
    baseStyles.push({backgroundColor: palette.primary_500});
  }
  if (shape === 'round') baseStyles.push(a.rounded_full);
  else if (shape === 'square') baseStyles.push(a.rounded_sm);
  return {baseStyles, hoverStyles};
}

// components/Button.tsx: forwardRef, not memo.
const Button = forwardRef(function Button(
  {children, style, variant, color, shape, label, onPress, onLongPress, hitSlop, ...rest},
  ref,
) {
  const t = useTheme();
  const [state, setState] = useState({pressed: false, hovered: false, focused: false});
  const onPressIn = useCallback(() => setState(s => ({...s, pressed: true})), []);
  const onPressOut = useCallback(() => setState(s => ({...s, pressed: false})), []);
  const onHoverIn = useCallback(() => setState(s => ({...s, hovered: true})), []);
  const onHoverOut = useCallback(() => setState(s => ({...s, hovered: false})), []);
  const onFocus = useCallback(() => setState(s => ({...s, focused: true})), []);
  const onBlur = useCallback(() => setState(s => ({...s, focused: false})), []);
  const {baseStyles, hoverStyles} = useMemo(
    () => buttonStyles(t, variant, color, shape),
    [t, variant, color, shape],
  );
  const context = useMemo(
    () => ({...state, variant, color, disabled: false}),
    [state, variant, color],
  );
  return (
    <Pressable
      ref={ref}
      role="button"
      accessibilityLabel={label}
      hitSlop={hitSlop}
      onPress={onPress}
      onLongPress={onLongPress}
      onPressIn={onPressIn}
      onPressOut={onPressOut}
      onHoverIn={onHoverIn}
      onHoverOut={onHoverOut}
      onFocus={onFocus}
      onBlur={onBlur}
      style={[
        a.flex_row,
        a.align_center,
        a.justify_center,
        baseStyles,
        style,
        (state.hovered || state.pressed) && hoverStyles,
      ]}
      {...rest}>
      <ButtonContext.Provider value={context}>{children}</ButtonContext.Provider>
    </Pressable>
  );
});

// components/Link.tsx: useLink, then Button.
function Link({to, label, onPress, children, style, ...rest}) {
  const href = useMemo(() => String(to), [to]);
  const onPressLink = useCallback(
    e => {
      onPress?.(e);
      void href;
    },
    [onPress, href],
  );
  const onLongPress = useCallback(() => {}, []);
  return (
    <Button
      label={label}
      onPress={onPressLink}
      onLongPress={onLongPress}
      style={style}
      role="link"
      {...rest}>
      {children}
    </Button>
  );
}

// view/com/util/Link.tsx, the noFeedback branch.
const OldLink = memo(function OldLink({style, onBeforePress, children, android_ripple}) {
  const onPress = useCallback(() => {
    onBeforePress?.();
  }, [onBeforePress]);
  return (
    <Pressable
      accessible={false}
      role="link"
      onPress={onPress}
      android_ripple={android_ripple}>
      <View style={style}>{children}</View>
    </Pressable>
  );
});

// InlineLinkText: a nested Text with press handlers.
function InlineLinkText({children, style, onPress, numberOfLines}) {
  const t = useTheme();
  const onLongPress = useCallback(() => {}, []);
  return (
    <Text
      role="link"
      onPress={onPress ?? noop}
      onLongPress={onLongPress}
      numberOfLines={numberOfLines}
      style={[{color: t.palette.primary_500}, style]}>
      {children}
    </Text>
  );
}

// ---------------------------------------------------------------------------
// Avatar
// ---------------------------------------------------------------------------

function MediaInsetBorder({radius}) {
  const t = useTheme();
  return (
    <View
      pointerEvents="none"
      style={[
        StyleSheet.absoluteFill,
        a.border,
        t.atoms.border_contrast_low,
        {borderRadius: radius, opacity: 0.6, overflow: 'hidden'},
      ]}
    />
  );
}

const UserAvatar = memo(function UserAvatar({size, avatar}) {
  const t = useTheme();
  const radius = Math.floor(size / 2);
  const source = useMemo(() => ({uri: avatar}), [avatar]);
  return (
    <View style={{width: size, height: size}}>
      {SHOW_IMAGES ? (
        <Image
          source={source}
          resizeMode="cover"
          style={[{width: size, height: size, borderRadius: radius}, t.atoms.bg_contrast_25]}
        />
      ) : (
        <View style={[{width: size, height: size, borderRadius: radius}, t.atoms.bg_contrast_50]} />
      )}
      <MediaInsetBorder radius={radius} />
    </View>
  );
});

const PreviewableUserAvatar = memo(function PreviewableUserAvatar({
  size,
  profile,
  onBeforePress,
  disableNavigation,
}) {
  const onPress = useCallback(() => {
    onBeforePress?.();
  }, [onBeforePress]);
  if (disableNavigation) {
    return <UserAvatar size={size} avatar={profile.avatar} />;
  }
  return (
    <Link
      to={`/profile/${profile.handle}`}
      label={profile.displayName || profile.handle}
      onPress={onPress}
      style={[a.rounded_full, {justifyContent: 'flex-start'}]}>
      <UserAvatar size={size} avatar={profile.avatar} />
    </Link>
  );
});

// ---------------------------------------------------------------------------
// Post meta, reason, replied-to
// ---------------------------------------------------------------------------

function ProfileBadges({profile}) {
  const state = useMemo(() => ({verified: profile.verified}), [profile]);
  if (!state.verified) return null;
  return (
    <View style={[a.flex_row, a.align_center, a.gap_2xs, {paddingLeft: 2}, a.self_center]}>
      <Icon size={12} color={palette.primary_500} />
    </View>
  );
}

function TimeElapsed({timestamp, children}) {
  const tick = useContext(TickContext);
  const timeElapsed = useMemo(() => ago(timestamp, tick), [timestamp, tick]);
  return children({timeElapsed});
}

const PostMeta = memo(function PostMeta({
  author,
  timestamp,
  editedAt,
  showAvatar,
  avatarSize,
  linkDisabled,
  onOpenAuthor,
}) {
  const t = useTheme();
  const displayName = author.displayName || author.handle;
  const onBeforePressAuthor = useCallback(() => {
    onOpenAuthor?.();
  }, [onOpenAuthor]);
  const onBeforePressPost = useCallback(() => {}, []);
  const timestampLabel = niceDate(timestamp);
  const MaybeLinkText = linkDisabled ? Text : InlineLinkText;

  return (
    <View style={[a.flex_1, a.flex_row, a.align_center, a.pb_xs, a.gap_xs, a.z_20]}>
      {showAvatar && (
        <View style={[a.self_center, {marginRight: 2}]}>
          <PreviewableUserAvatar size={avatarSize || 16} profile={author} disableNavigation={linkDisabled} />
        </View>
      )}
      <View style={[a.flex_row, a.align_end, a.flex_shrink]}>
        <View style={[a.flex_row, a.align_end, a.flex_shrink]}>
          <MaybeLinkText
            numberOfLines={1}
            onPress={linkDisabled ? undefined : onBeforePressAuthor}
            style={[
              a.text_md,
              a.font_semi_bold,
              t.atoms.text,
              a.leading_tight_md,
              {flexShrink: 0, maxWidth: '70%'},
            ]}>
            {'‪' + displayName + '‬'}
          </MaybeLinkText>
          <ProfileBadges profile={author} />
          <MaybeLinkText
            numberOfLines={1}
            onPress={linkDisabled ? undefined : onBeforePressAuthor}
            style={[a.text_md, t.atoms.text_contrast_medium, a.leading_tight_md, {flexShrink: 10}]}>
            {' @' + author.handle}
          </MaybeLinkText>
        </View>
        <TimeElapsed timestamp={timestamp}>
          {({timeElapsed}) => (
            <MaybeLinkText
              accessibilityLabel={timestampLabel}
              onPress={linkDisabled ? undefined : onBeforePressPost}
              style={[
                a.pl_xs,
                a.text_md,
                a.leading_tight_md,
                !IS_IOS && {flexGrow: 1},
                a.text_right,
                t.atoms.text_contrast_medium,
              ]}>
              {IS_IOS && (
                <Text style={[a.text_md, a.leading_tight_md, t.atoms.text_contrast_medium]}>
                  {'· '}
                </Text>
              )}
              {timeElapsed}
            </MaybeLinkText>
          )}
        </TimeElapsed>
        {editedAt && (
          <View style={[a.self_center, a.pl_xs]}>
            <Icon size={14} />
          </View>
        )}
      </View>
    </View>
  );
});

function PostFeedReason({reason, onOpenReposter}) {
  const t = useTheme();
  return (
    <Link
      to={`/profile/${reason.by.handle}`}
      label="Reposted by"
      onPress={onOpenReposter}
      style={[a.flex_row, a.align_center, {marginBottom: 2, marginLeft: -16, justifyContent: 'flex-start'}]}>
      <Icon size={13} color={t.palette.contrast_700} style={{marginRight: 3}} />
      <Text
        numberOfLines={1}
        style={[a.text_sm, a.font_medium, t.atoms.text_contrast_medium, a.flex_shrink]}>
        {'Reposted by ' + (reason.by.displayName || reason.by.handle)}
      </Text>
    </Link>
  );
}

function PostRepliedTo({parentAuthor}) {
  const t = useTheme();
  return (
    <View style={[a.flex_row, a.align_center, a.pb_xs, a.gap_xs]}>
      <Icon size={12} color={t.palette.contrast_500} style={{top: -1}} />
      <Text numberOfLines={1} style={[a.flex_1, a.text_sm, t.atoms.text_contrast_medium]}>
        {'Replied to '}
        <InlineLinkText style={[a.text_sm, t.atoms.text_contrast_medium]}>
          {parentAuthor.displayName || parentAuthor.handle}
        </InlineLinkText>
      </Text>
    </View>
  );
}

// ---------------------------------------------------------------------------
// Rich text
// ---------------------------------------------------------------------------

function RichTextTag({children, style}) {
  const [open, setOpen] = useState(false);
  const menu = useMemo(() => ({open, setOpen}), [open]);
  const onPress = useCallback(() => menu.setOpen(true), [menu]);
  return (
    <InlineLinkText style={style} onPress={onPress}>
      {children}
    </InlineLinkText>
  );
}

function RichText({value, style, numberOfLines, disableLinks}) {
  const {text, facets} = value;
  if (!facets.length || disableLinks) {
    return (
      <Text numberOfLines={numberOfLines} style={[a.text_md, theme.atoms.text, style]}>
        {text}
      </Text>
    );
  }
  const els = [];
  let at = 0;
  facets.forEach((f, i) => {
    if (f.start > at) els.push(text.slice(at, f.start));
    const seg = text.slice(f.start, f.end);
    if (f.type === 'tag') {
      els.push(
        <RichTextTag key={i} style={style}>
          {seg}
        </RichTextTag>,
      );
    } else {
      els.push(
        <InlineLinkText key={i} style={style} onPress={noop}>
          {f.type === 'link' ? seg.replace(/^https?:\/\//, '').slice(0, 30) : seg}
        </InlineLinkText>,
      );
    }
    at = f.end;
  });
  if (at < text.length) els.push(text.slice(at));
  return (
    <Text numberOfLines={numberOfLines} style={[a.text_md, theme.atoms.text, style]}>
      {els}
    </Text>
  );
}

// ---------------------------------------------------------------------------
// Embeds
// ---------------------------------------------------------------------------

function ContentHider({children, style}) {
  return <View style={style}>{children}</View>;
}

function AltBadge() {
  return (
    <View style={{position: 'absolute', bottom: 4, right: 4, flexDirection: 'row', gap: 3}}>
      <View style={[a.justify_center, a.rounded_sm, {padding: 4, backgroundColor: 'rgba(0,0,0,0.75)', opacity: 0.8}]}>
        <Text style={{fontSize: 8, fontWeight: '700', color: palette.white}}>ALT</Text>
      </View>
    </View>
  );
}

function ImageView({uri, style}) {
  const source = useMemo(() => ({uri}), [uri]);
  return SHOW_IMAGES ? (
    <Image source={source} resizeMode="cover" style={style} />
  ) : (
    <View style={[style, {backgroundColor: palette.contrast_50}]} />
  );
}

function AutoSizedImage({image}) {
  const t = useTheme();
  const aspect = image.aspectRatio.width / image.aspectRatio.height;
  const onPress = useCallback(() => {}, []);
  return (
    <View style={{width: '100%'}}>
      <View style={[a.overflow_hidden, {paddingTop: `${Math.min(1 / aspect, 16 / 9) * 100}%`}]}>
        <View style={[StyleSheet.absoluteFill, a.flex_row]}>
          <View style={[{height: '100%', aspectRatio: Math.max(aspect, 0.5)}, a.rounded_md, a.overflow_hidden]}>
            <Pressable
              onPress={onPress}
              android_ripple={{color: 'rgba(0,0,0,0.2)', foreground: true}}
              style={[{height: '100%'}, a.rounded_md, a.overflow_hidden]}>
              <Animated.View collapsable={false} style={[a.flex_1, t.atoms.bg_contrast_25]}>
                <ImageView uri={image.thumb} style={{width: '100%', height: '100%'}} />
                <MediaInsetBorder radius={12} />
                {image.alt ? <AltBadge /> : null}
              </Animated.View>
            </Pressable>
          </View>
        </View>
      </View>
    </View>
  );
}

function GalleryItem({image, style}) {
  const t = useTheme();
  const ref = useRef(null);
  const onPress = useCallback(() => {}, []);
  return (
    <Animated.View ref={ref} style={[a.flex_1, style]}>
      <Pressable onPress={onPress} style={[a.flex_1, a.overflow_hidden, t.atoms.bg_contrast_25]}>
        <ImageView uri={image.thumb} style={a.flex_1} />
        <MediaInsetBorder radius={0} />
      </Pressable>
      {image.alt ? <AltBadge /> : null}
    </Animated.View>
  );
}

function ImageLayoutGrid({images}) {
  const n = images.length;
  let inner;
  if (n === 2) {
    inner = (
      <View style={[a.flex_1, a.flex_row, a.gap_xs]}>
        <View style={[a.flex_1, {aspectRatio: 1}]}>
          <GalleryItem image={images[0]} />
        </View>
        <View style={[a.flex_1, {aspectRatio: 1}]}>
          <GalleryItem image={images[1]} />
        </View>
      </View>
    );
  } else if (n === 3) {
    inner = (
      <View style={[a.flex_1, a.flex_row, a.gap_xs]}>
        <View style={[a.flex_1, {aspectRatio: 1}]}>
          <GalleryItem image={images[0]} />
        </View>
        <View style={[a.flex_1, {aspectRatio: 1}, a.gap_xs]}>
          <View style={a.flex_1}>
            <GalleryItem image={images[1]} />
          </View>
          <View style={a.flex_1}>
            <GalleryItem image={images[2]} />
          </View>
        </View>
      </View>
    );
  } else {
    inner = (
      <>
        <View style={[a.flex_row, a.gap_xs]}>
          <View style={[a.flex_1, {aspectRatio: 1.5}]}>
            <GalleryItem image={images[0]} />
          </View>
          <View style={[a.flex_1, {aspectRatio: 1.5}]}>
            <GalleryItem image={images[1]} />
          </View>
        </View>
        <View style={[a.flex_row, a.gap_xs]}>
          <View style={[a.flex_1, {aspectRatio: 1.5}]}>
            <GalleryItem image={images[2]} />
          </View>
          <View style={[a.flex_1, {aspectRatio: 1.5}]}>
            <GalleryItem image={images[3]} />
          </View>
        </View>
      </>
    );
  }
  return (
    <View>
      <View style={[a.gap_xs, a.rounded_md, a.overflow_hidden]}>{inner}</View>
    </View>
  );
}

function ImageEmbed({embed}) {
  const images = embed.images;
  return (
    <ContentHider>
      <View style={a.mt_sm}>
        {images.length === 1 ? <AutoSizedImage image={images[0]} /> : <ImageLayoutGrid images={images} />}
      </View>
    </ContentHider>
  );
}

function ExternalEmbed({embed}) {
  const t = useTheme();
  const {external} = embed;
  const domain = useMemo(() => external.uri.split('/')[2], [external.uri]);
  return (
    <ContentHider>
      <Link to={external.uri} label={external.title} style={[a.rounded_md, {alignItems: 'stretch'}]}>
        <View
          style={[
            a.flex_1,
            a.rounded_md,
            a.overflow_hidden,
            a.border,
            t.atoms.border_contrast_low,
            a.mt_sm,
            {width: '100%', flexDirection: 'column'},
          ]}>
          {external.thumb ? (
            <ImageView uri={external.thumb} style={{aspectRatio: 1200 / 630}} />
          ) : null}
          <View
            style={[
              a.flex_1,
              a.pt_sm,
              {gap: 3},
              external.thumb ? [a.border_t, t.atoms.border_contrast_low] : null,
            ]}>
            <View style={[{gap: 3}, a.pb_xs, a.px_md]}>
              <Text numberOfLines={3} style={[a.text_md, a.font_semi_bold, t.atoms.text]}>
                {external.title}
              </Text>
              {external.description ? (
                <Text numberOfLines={external.thumb ? 2 : 4} style={[a.text_sm, t.atoms.text]}>
                  {external.description}
                </Text>
              ) : null}
            </View>
            <View style={a.px_md}>
              <View style={[a.border_t, t.atoms.border_contrast_low]} />
              <View style={[a.flex_row, a.align_center, a.gap_2xs, {paddingBottom: 8, paddingTop: 6}]}>
                <Icon size={12} color={t.palette.contrast_400} />
                <Text numberOfLines={1} style={[a.text_xs, t.atoms.text_contrast_medium]}>
                  {domain}
                </Text>
              </View>
            </View>
          </View>
        </View>
      </Link>
    </ContentHider>
  );
}

const ReportDialogMetadataContext = createContext(null);

function SubtleHover({pressed}) {
  const t = useTheme();
  return (
    <View
      pointerEvents="none"
      style={[
        StyleSheet.absoluteFill,
        t.atoms.bg_contrast_50,
        a.rounded_md,
        {opacity: pressed ? 0.5 : 0},
      ]}
    />
  );
}

function useInteractionState() {
  const [state, setState] = useState(false);
  const onIn = useCallback(() => setState(true), []);
  const onOut = useCallback(() => setState(false), []);
  return {state, onIn, onOut};
}

function QuoteEmbed({quote}) {
  const t = useTheme();
  const moderation = useMemo(() => ({ui: () => ({blur: false})}), []);
  const hover = useInteractionState();
  const pressed = useInteractionState();
  const richText = useMemo(() => ({text: quote.text, facets: quote.facets}), [quote]);
  const metadata = useMemo(() => ({uri: quote.uri}), [quote.uri]);
  void moderation;
  void hover;
  return (
    <GalleryBleed>
      <View style={[a.mt_sm]}>
        <ContentHider style={[a.rounded_md, a.border, t.atoms.border_contrast_low]}>
          <SubtleHover pressed={pressed.state} />
          <Pressable onPressIn={pressed.onIn} onPressOut={pressed.onOut} style={a.p_md}>
            <ReportDialogMetadataContext.Provider value={metadata}>
              <PostMeta
                author={quote.author}
                timestamp={quote.indexedAt}
                showAvatar
                linkDisabled
              />
              {quote.text ? <RichText value={richText} numberOfLines={20} disableLinks /> : null}
              {quote.embed ? <Embed embed={quote.embed} isWithinQuote /> : null}
            </ReportDialogMetadataContext.Provider>
          </Pressable>
        </ContentHider>
      </View>
    </GalleryBleed>
  );
}

function Embed({embed, isWithinQuote}) {
  if (embed.type === 'images') return <ImageEmbed embed={embed} />;
  if (embed.type === 'external') return <ExternalEmbed embed={embed} />;
  if (isWithinQuote) return null;
  if (embed.type === 'record') return <QuoteEmbed quote={embed.record} />;
  if (embed.type === 'recordWithMedia') {
    return (
      <View>
        <Embed embed={embed.media} />
        <QuoteEmbed quote={embed.record} />
      </View>
    );
  }
  return null;
}

// Gallery/Bleed.tsx: a context, and the child gets overflow hidden.
const GalleryBleedContext = createContext(null);
function GalleryBleed({children}) {
  const ref = useRef(null);
  const value = useMemo(() => ({ref}), []);
  const child = React.Children.only(children);
  return (
    <GalleryBleedContext.Provider value={value}>
      {React.cloneElement(child, {style: [child.props.style, {overflow: 'hidden'}]})}
    </GalleryBleedContext.Provider>
  );
}

// ---------------------------------------------------------------------------
// Post controls
// ---------------------------------------------------------------------------

const DEFAULT_HITSLOP = {top: 5, bottom: 10, left: 10, right: 10};
const PostControlContext = createContext({});

function PostControlButton({onPress, onLongPress, children, big, active, activeColor, label, hitSlop}) {
  const t = useTheme();
  const ctx = useMemo(
    () => ({
      big,
      active,
      color: {color: activeColor && active ? activeColor : t.palette.contrast_500},
    }),
    [big, active, activeColor, t.palette.contrast_500],
  );
  const style = useMemo(() => [a.flex_row, a.align_center, a.gap_xs, a.bg_transparent, {padding: 5}], []);
  const handlePress = useMemo(() => {
    if (!onPress) return undefined;
    return evt => onPress(evt);
  }, [onPress]);
  const handleLongPress = useMemo(() => {
    if (!onLongPress) return undefined;
    return evt => onLongPress(evt);
  }, [onLongPress]);
  return (
    <Button
      onPress={handlePress}
      onLongPress={handleLongPress}
      style={style}
      shape="round"
      variant="ghost"
      color="secondary"
      label={label}
      hitSlop={{...DEFAULT_HITSLOP, ...(hitSlop || {})}}>
      <PostControlContext.Provider value={ctx}>{children}</PostControlContext.Provider>
    </Button>
  );
}

function PostControlButtonIcon({style}) {
  const {big, color} = useContext(PostControlContext);
  return <Icon size={big ? 22 : 18} color={color.color} style={[a.pointer_events_none, style]} />;
}

function PostControlButtonText({children}) {
  const {big, active, color} = useContext(PostControlContext);
  return (
    <Text
      style={[
        color,
        big ? a.text_md : a.text_sm,
        active && a.font_semi_bold,
        {includeFontPadding: false, textAlignVertical: 'center'},
      ]}>
      {children}
    </Text>
  );
}

// Dialog.Outer: closed in the feed, so it renders nothing.
function DialogOuter() {
  const ref = useRef(null);
  const [isOpen, setIsOpen] = useState(false);
  const open = useCallback(() => setIsOpen(true), []);
  const close = useCallback(() => setIsOpen(false), []);
  const ctx = useMemo(() => ({ref, open, close}), [open, close]);
  void ctx;
  return isOpen ? <View /> : null;
}

const RepostButton = memo(function RepostButton({isReposted, repostCount, onRepost, big}) {
  const t = useTheme();
  const onPress = useCallback(() => onRepost(), [onRepost]);
  return (
    <>
      <PostControlButton
        big={big}
        active={isReposted}
        activeColor={t.palette.green}
        onPress={onPress}
        label={`Repost (${repostCount})`}>
        <PostControlButtonIcon />
        {repostCount > 0 && <PostControlButtonText>{formatPostStatCount(repostCount)}</PostControlButtonText>}
      </PostControlButton>
      <DialogOuter />
    </>
  );
});

function AnimatedLikeIcon({isLiked}) {
  const t = useTheme();
  return (
    <View>
      {isLiked ? (
        <Animated.View>
          <Icon size={18} color={t.palette.pink} />
        </Animated.View>
      ) : (
        <PostControlButtonIcon />
      )}
    </View>
  );
}

function CountWheel({count, renderCount}) {
  if (count <= 0) return null;
  return (
    <View style={a.justify_center}>
      <Animated.View key={count}>{renderCount({count})}</Animated.View>
    </View>
  );
}

const BookmarkButton = memo(function BookmarkButton({post, big, hitSlop}) {
  const t = useTheme();
  const [bookmarked, setBookmarked] = useState(!!post.viewer.bookmarked);
  const onPress = useCallback(() => setBookmarked(b => !b), []);
  return (
    <PostControlButton
      big={big}
      active={bookmarked}
      activeColor={t.palette.primary_500}
      onPress={onPress}
      hitSlop={hitSlop}
      label="Bookmark">
      <PostControlButtonIcon />
    </PostControlButton>
  );
});

function EventStopper({children}) {
  const stop = useCallback(() => true, []);
  return <View onStartShouldSetResponder={stop}>{children}</View>;
}

const MenuContext = createContext(null);
function MenuRoot({children}) {
  const [open, setOpen] = useState(false);
  const ctx = useMemo(() => ({open, setOpen}), [open]);
  return <MenuContext.Provider value={ctx}>{children}</MenuContext.Provider>;
}
function MenuTrigger({children}) {
  const {setOpen} = useContext(MenuContext);
  const onPress = useCallback(() => setOpen(true), [setOpen]);
  return children({onPress});
}

const MenuButton = memo(function MenuButton({big, hitSlop, label}) {
  return (
    <EventStopper>
      <MenuRoot>
        <MenuTrigger>
          {({onPress}) => (
            <PostControlButton big={big} onPress={onPress} hitSlop={hitSlop} label={label}>
              <PostControlButtonIcon />
            </PostControlButton>
          )}
        </MenuTrigger>
      </MenuRoot>
    </EventStopper>
  );
});

const PostControls = memo(function PostControls({post, onPressReply, big}) {
  const t = useTheme();
  const [liked, setLiked] = useState(!!post.viewer.like);
  const [reposted, setReposted] = useState(false);
  const [hasBeenToggled, setHasBeenToggled] = useState(false);
  const likeCount = post.likeCount + (liked && !post.viewer.like ? 1 : 0);
  const onPressToggleLike = useCallback(() => {
    setHasBeenToggled(true);
    setLiked(l => !l);
  }, []);
  const onRepost = useCallback(() => setReposted(r => !r), []);
  const secondary = useMemo(() => ({gap: big ? 8 : 4}), [big]);
  void hasBeenToggled;

  return (
    <View style={[a.flex_row, a.justify_between, a.align_center, !big && a.pt_2xs, a.gap_md]}>
      <View style={[a.flex_row, a.flex_1, {maxWidth: 320}]}>
        <View style={[a.flex_1, a.align_start, {marginLeft: big ? -2 : -6}]}>
          <PostControlButton onPress={onPressReply} big={big} label={`Reply (${post.replyCount})`}>
            <PostControlButtonIcon />
            {post.replyCount > 0 && (
              <PostControlButtonText>{formatPostStatCount(post.replyCount)}</PostControlButtonText>
            )}
          </PostControlButton>
        </View>
        <View style={[a.flex_1, a.align_start]}>
          <RepostButton
            isReposted={reposted}
            repostCount={post.repostCount + post.quoteCount}
            onRepost={onRepost}
            big={big}
          />
        </View>
        <View style={[a.flex_1, a.align_start]}>
          <PostControlButton
            big={big}
            active={liked}
            activeColor={t.palette.pink}
            onPress={onPressToggleLike}
            label={`Like (${likeCount})`}>
            <AnimatedLikeIcon isLiked={liked} />
            <CountWheel
              count={likeCount}
              renderCount={({count}) => <PostControlButtonText>{formatPostStatCount(count)}</PostControlButtonText>}
            />
          </PostControlButton>
        </View>
        <View />
      </View>
      <View style={[a.flex_row, a.justify_end, secondary]}>
        <BookmarkButton post={post} big={big} hitSlop={{right: secondary.gap / 2}} />
        <MenuButton big={big} label="Share" hitSlop={{left: secondary.gap / 2, right: secondary.gap / 2}} />
        <MenuButton big={big} label="Open post options menu" hitSlop={{left: secondary.gap / 2}} />
      </View>
    </View>
  );
});

// ---------------------------------------------------------------------------
// Feed item
// ---------------------------------------------------------------------------

const FeedItemContext = createContext(null);

const PostContent = memo(function PostContent({post, richText}) {
  const [limitLines, setLimitLines] = useState(() => richText.text.split('\n').length >= 25);
  const record = useMemo(() => ({text: post.text}), [post]);
  const onPressShowMore = useCallback(() => setLimitLines(false), []);
  void record;
  void onPressShowMore;
  return (
    <ContentHider>
      {richText.text ? (
        <View style={a.mb_2xs}>
          <RichText value={richText} numberOfLines={limitLines ? 25 : undefined} style={[a.flex_1, a.text_md]} />
        </View>
      ) : null}
      {post.embed ? (
        <View style={a.pb_xs}>
          <Embed embed={post.embed} />
        </View>
      ) : null}
    </ContentHider>
  );
});

const FeedItemInner = memo(function FeedItemInner({
  post,
  richText,
  reason,
  parentAuthor,
  showReplyTo,
  isThreadParent,
  isThreadChild,
  isThreadLastChild,
  hideTopBorder,
}) {
  useHiddenHookCost();
  const t = useTheme();
  const [hover, setHover] = useState(false);
  const href = useMemo(() => `/profile/${post.author.handle}/post/${post.uri.split('/').pop()}`, [post]);
  const onPressReply = useCallback(() => {}, []);
  const onOpenAuthor = useCallback(() => {}, []);
  const onOpenReposter = useCallback(() => {}, []);
  const onBeforePress = useCallback(() => {
    void href;
  }, [href]);
  const additionalPostAlerts = useMemo(() => [], []);
  void hover;
  void setHover;
  void additionalPostAlerts;

  const outerStyles = [
    styles.outer,
    {
      borderColor: t.palette.contrast_100,
      paddingBottom: isThreadLastChild || (!isThreadChild && !isThreadParent) ? 8 : undefined,
      borderTopWidth: hideTopBorder || isThreadChild ? 0 : StyleSheet.hairlineWidth,
    },
  ];

  return (
    <GalleryBleed>
      <OldLink style={outerStyles} onBeforePress={onBeforePress} android_ripple={RIPPLE}>
        <View style={{flexDirection: 'row', gap: 10, paddingLeft: 8}}>
          <View style={{width: 42}}>
            {isThreadChild && (
              <View style={[styles.replyLine, {backgroundColor: t.palette.contrast_100, marginBottom: 4}]} />
            )}
          </View>
          <View style={[a.pt_sm, a.flex_shrink]}>
            {reason && <PostFeedReason reason={reason} onOpenReposter={onOpenReposter} />}
          </View>
        </View>

        <View style={styles.layout}>
          <View style={styles.layoutAvi}>
            <PreviewableUserAvatar size={42} profile={post.author} onBeforePress={onOpenAuthor} />
            {isThreadParent && (
              <View style={[styles.replyLine, {backgroundColor: t.palette.contrast_100, marginTop: 4}]} />
            )}
          </View>
          <View style={styles.layoutContent}>
            <PostMeta
              author={post.author}
              timestamp={post.indexedAt}
              editedAt={post.editedAt}
              onOpenAuthor={onOpenAuthor}
            />
            {showReplyTo && parentAuthor && <PostRepliedTo parentAuthor={parentAuthor} />}
            <PostContent post={post} richText={richText} />
            <PostControls post={post} onPressReply={onPressReply} />
          </View>
        </View>
      </OldLink>
    </GalleryBleed>
  );
});

const RIPPLE = {color: palette.contrast_25};

// PostFeedItem.tsx: not memo.
function PostFeedItem(props) {
  const {post} = props;
  const richText = useMemo(() => ({text: post.text, facets: post.facets}), [post]);
  const metadata = useMemo(() => ({uri: post.uri}), [post.uri]);
  const feedItem = useMemo(() => ({uri: post.uri, send: noop}), [post.uri]);
  return (
    <ReportDialogMetadataContext.Provider value={metadata} key={post.uri}>
      <FeedItemContext.Provider value={feedItem}>
        <FeedItemInner {...props} richText={richText} />
      </FeedItemContext.Provider>
    </ReportDialogMetadataContext.Provider>
  );
}

// ---------------------------------------------------------------------------
// Other rows
// ---------------------------------------------------------------------------

const ME = {handle: 'me.bsky.social', displayName: 'Me', avatar: 'https://picsum.photos/seed/me/96/96'};

function ComposerPrompt() {
  const t = useTheme();
  const onPress = useCallback(() => {}, []);
  return (
    <Pressable onPress={onPress} style={[a.flex_row, a.align_center, {paddingHorizontal: 18, paddingVertical: 10, gap: 12}]}>
      <UserAvatar size={42} avatar={ME.avatar} />
      <Text style={[a.flex_1, a.text_md, t.atoms.text_contrast_medium]}>{"What's up?"}</Text>
      <Pressable onPress={onPress} style={[a.rounded_full, {padding: 3}, t.atoms.bg_contrast_25]}>
        <Icon size={18} />
      </Pressable>
      <Pressable onPress={onPress} style={[a.rounded_full, {padding: 3}, t.atoms.bg_contrast_25]}>
        <Icon size={18} />
      </Pressable>
    </Pressable>
  );
}

function ViewFullThread() {
  const t = useTheme();
  return (
    <Link to="/thread" label="View full thread" style={[a.flex_row, a.align_center, {paddingHorizontal: 18, gap: 10, justifyContent: 'flex-start'}]}>
      <View style={{width: 42, alignItems: 'center', gap: 4, paddingVertical: 4}}>
        <View style={{width: 4, height: 4, borderRadius: 2, backgroundColor: t.palette.contrast_100}} />
        <View style={{width: 4, height: 4, borderRadius: 2, backgroundColor: t.palette.contrast_100}} />
        <View style={{width: 4, height: 4, borderRadius: 2, backgroundColor: t.palette.contrast_100}} />
      </View>
      <Text style={[a.text_md, {color: t.palette.primary_500}]}>View full thread</Text>
    </Link>
  );
}

// Reanimated's Animated.FlatList renders each cell in an animated view.
function CellRendererComponent({onLayout, style, children}) {
  return (
    <Animated.View onLayout={onLayout} style={style}>
      {children}
    </Animated.View>
  );
}

// ---------------------------------------------------------------------------
// Feed
// ---------------------------------------------------------------------------

const SCROLLED_DOWN_LIMIT = 200;
const VIEWABILITY_CONFIG = {itemVisiblePercentThreshold: 40, minimumViewTime: 500};

export default function BlueskyFeedRepro({topInset = 0, bottomInset = 0}) {
  const windowHeight = Dimensions.get('window').height;
  // useHeaderOffset.ts: 52 + top inset + 23 + 20 x fontScale - 4
  const headerOffset = 52 + topInset + 23 + 20 - 4;
  const bottomBar = Math.min(Math.max(60 + bottomInset, 60), 75);
  // useInitialNumToRender.ts
  const initialNumToRender = Math.max(1, Math.floor((windowHeight - topInset - bottomBar) / 100));

  const [refreshing, setRefreshing] = useState(false);
  const [isScrolledDown, setIsScrolledDown] = useState(false);
  const scrolledDownRef = useRef(false);
  // Minimal shell mode: the header and the bottom bar slide away when you
  // scroll down. Bluesky does this on the UI thread; so does this.
  const scrollY = useRef(new Animated.Value(0)).current;
  const shellOffset = useMemo(
    () => Animated.diffClamp(scrollY, 0, headerOffset),
    [scrollY, headerOffset],
  );
  const seenRef = useRef(new Set());

  const onScrollJS = useCallback(e => {
    const didScrollDown = e.nativeEvent.contentOffset.y > SCROLLED_DOWN_LIMIT;
    if (scrolledDownRef.current !== didScrollDown) {
      scrolledDownRef.current = didScrollDown;
      setIsScrolledDown(didScrollDown);
    }
  }, []);

  const onViewableItemsChanged = useCallback(({changed}) => {
    for (const item of changed) {
      if (item.isViewable) seenRef.current.add(item.key);
    }
  }, []);

  const onRefresh = useCallback(() => {
    setRefreshing(true);
    setTimeout(() => setRefreshing(false), 500);
  }, []);

  const renderItem = useCallback(({item: row, index: rowIndex}) => {
    if (row.type === 'composerPrompt') return <ComposerPrompt />;
    if (row.type === 'sliceViewFullThread') return <ViewFullThread />;
    if (row.type === 'sliceItem') {
      const {items, index} = row;
      const item = items[index];
      const isThreadChild = items.length > 1 && index > 0;
      const isThreadParent = items.length > 1 && index < items.length - 1;
      return (
        <PostFeedItem
          post={item}
          reason={index === 0 ? row.reason : undefined}
          parentAuthor={row.parentAuthor}
          showReplyTo={row.showReplyTo}
          isThreadParent={isThreadParent}
          isThreadChild={isThreadChild}
          isThreadLastChild={isThreadChild && items.length === index + 1}
          hideTopBorder={rowIndex === 0 && index === 0}
        />
      );
    }
    return null;
  }, []);

  const FeedFooter = useCallback(
    () => <View style={{height: Math.max(headerOffset, 32) * 2}} />,
    [headerOffset],
  );

  const onScroll = useMemo(
    () =>
      Animated.event([{nativeEvent: {contentOffset: {y: scrollY}}}], {
        useNativeDriver: true,
        listener: onScrollJS,
      }),
    [scrollY, onScrollJS],
  );

  const contentContainerStyle = useMemo(() => ({minHeight: windowHeight * 1.5}), [windowHeight]);

  return (
    <ThemeContext.Provider value={theme}>
      <TickContext.Provider value={TICK}>
        <View style={styles.screen}>
          <Animated.FlatList
            data={FEED}
            keyExtractor={keyExtractor}
            renderItem={renderItem}
            CellRendererComponent={CellRendererComponent}
            ListFooterComponent={FeedFooter}
            refreshControl={
              <RefreshControl
                refreshing={refreshing}
                onRefresh={onRefresh}
                tintColor={palette.black}
                progressViewOffset={headerOffset}
              />
            }
            onScroll={onScroll}
            onViewableItemsChanged={onViewableItemsChanged}
            viewabilityConfig={VIEWABILITY_CONFIG}
            onEndReached={noop}
            initialNumToRender={initialNumToRender}
            style={{paddingTop: headerOffset}}
            contentContainerStyle={contentContainerStyle}
            scrollIndicatorInsets={{top: headerOffset, right: 1}}
            {...FEED_LIST_PROPS}
          />
          <Header height={headerOffset} topInset={topInset} offset={shellOffset} />
          <BottomBar
            height={60}
            bottomInset={bottomInset}
            offset={shellOffset}
            headerOffset={headerOffset}
          />
        </View>
      </TickContext.Provider>
    </ThemeContext.Provider>
  );
}

const TICK = Date.now();
const keyExtractor = item => item.key;

function Header({height, topInset, offset}) {
  const t = useTheme();
  const transform = useMemo(
    () => [{translateY: Animated.multiply(offset, -1)}],
    [offset],
  );
  return (
    <Animated.View
      style={[
        styles.header,
        {height, paddingTop: topInset, borderBottomWidth: StyleSheet.hairlineWidth, transform},
        t.atoms.border_contrast_low,
      ]}>
      <View style={[a.flex_row, a.align_center, a.justify_between, {height: 52, paddingHorizontal: 16}]}>
        <Icon size={24} color={palette.black} />
        <Icon size={28} color={palette.primary_500} />
        <Icon size={24} color={palette.black} />
      </View>
      <View style={[a.flex_row, {paddingHorizontal: 16, gap: 24}]}>
        <Text style={[a.text_md, a.font_semi_bold, t.atoms.text]}>Following</Text>
        <Text style={[a.text_md, t.atoms.text_contrast_medium]}>Discover</Text>
      </View>
    </Animated.View>
  );
}

function BottomBar({height, bottomInset, offset, headerOffset}) {
  const transform = useMemo(
    () => [
      {
        translateY: offset.interpolate({
          inputRange: [0, headerOffset],
          outputRange: [0, height],
        }),
      },
    ],
    [offset, headerOffset, height],
  );
  return (
    <Animated.View style={[styles.bottomBar, {height: height + bottomInset, paddingBottom: bottomInset, transform}]}>
      {[0, 1, 2, 3, 4].map(i => (
        <Icon key={i} size={26} color={palette.black} />
      ))}
    </Animated.View>
  );
}

const styles = StyleSheet.create({
  screen: {flex: 1, backgroundColor: palette.white},
  outer: {paddingLeft: 10, paddingRight: 15},
  replyLine: {flexGrow: 1, width: 2, marginLeft: 'auto', marginRight: 'auto'},
  layout: {flexDirection: 'row', marginTop: 1},
  layoutAvi: {paddingLeft: 8, paddingRight: 10},
  layoutContent: {flex: 1},
  header: {
    position: 'absolute',
    top: 0,
    left: 0,
    right: 0,
    backgroundColor: palette.white,
  },
  bottomBar: {
    position: 'absolute',
    bottom: 0,
    left: 0,
    right: 0,
    flexDirection: 'row',
    justifyContent: 'space-around',
    alignItems: 'center',
    backgroundColor: palette.white,
    borderTopWidth: StyleSheet.hairlineWidth,
    borderColor: palette.contrast_100,
  },
});
